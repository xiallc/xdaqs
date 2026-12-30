/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2021 XIA LLC, All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/** @file eeprom.cpp
 * @brief Implements data structures and functions for working with EEPROMs
 */

#include <algorithm>
#include <map>
#include <mutex>

#include <pixie/eeprom.hpp>
#include <pixie/log.hpp>
#include <pixie/mib.hpp>
#include <pixie/utils/numerics.hpp>

namespace xia {
namespace pixie {
namespace eeprom {

static const std::map<tag, element_decs> descriptors = {
    { tag::model, { tag::model, "model", string, 16, true, false } },
    { tag::serial_num, { tag::serial_num, "serial num", num32, 4, true, false } },
    { tag::revision, { tag::revision, "revision", num8, 1, true, false } },
    { tag::major_revision, { tag::major_revision, "major revision", num8, 1, true, false } },
    { tag::minor_revision, { tag::minor_revision, "minor revision", num8, 1, true, false } },
    { tag::mod_strike, { tag::mod_strike, "mod-strike", num8, 1, true, false } },
    { tag::max_channels, { tag::max_channels, "max-channels", num8, 1, false, false } },
    { tag::index,  {tag::index, "index", num16, 2, false, false } },
    { tag::size, { tag::size, "size", num16, 2, false, false } },
    { tag::format_ver, {tag::format_ver, "format ver", num8, 1, false, false } },
    { tag::db, { tag::db, "daughter board", num8, 2, false, false } },
    { tag::adcs, { tag::size, "size", num8, 1, false, false } },
    { tag::adc_bits, { tag::adc_bits, "adc bits", num8, 1, false, false } },
    { tag::adc_msps, { tag::adc_msps, "adc msps", num16, 2, false, false } },
    { tag::fpga_clk, { tag::fpga_clk, "fpga clk", num8, 2, false, false } },
    { tag::end, {tag::end, "end", null, 0, true, false } } };

eeprom_ptr prom;

header::header() {
    clear();
}

void header::clear() {
    crc = 0;
    control = 0;
}

int header::version() const {
    return int(control & 0xf);
}

eeprom::eeprom() {
    clear();
}

void eeprom::clear() {
    data.clear();
    hdr.clear();
    crc.clear();
    format = -1;
    model.clear();
    serial_num = 0;
    revision = 0;
    major_revision = 0;
    minor_revision = 0;
    mod_strike = 0;
    num_channels = 0;
    max_channels = 0;
    configs.clear();
    dbs.clear();
}

void eeprom::clear_data() {
    data.clear();
    hdr.clear();
    crc.clear();
}

bool eeprom::valid() const {
    return hdr.crc != 0 && hdr.crc == crc.value;
}

void eeprom::read() {
    clear();
    if (reader) {
        reader(*this);
    }
}

void eeprom::process() {
    if (!data.empty()) {
        hdr.crc = get32<uint32_t>(0);
        crc.update(data, sizeof(crc.value));
    }

    /*
     * If the checksum is invalid let the platform specific format
     * handler deal with it.
     */
    if (data.empty() || crc.value != hdr.crc) {
        if (parser) {
            parser(*this, false);
        } else {
            throw error(error::code::device_eeprom_failure, "invalid EEPROM format");
        }
    } else {
        hdr.control = get8<uint8_t>(4);
        format = hdr.version();
        serial_num = get_number(tag::serial_num);
        revision = get_number(tag::revision);
        major_revision = get_number(tag::major_revision);
        minor_revision = get_number(tag::minor_revision);
        mod_strike = get_number(tag::mod_strike);
        /*
         * Loop looking for all daughter boards starting from `1` up to the
         * number declared in the EEPROM.
         *
         * There is no ordering in the EEPROM as the position field defines the
         * channel ordering not the location of the DB entry in the EEPROM.
         *
         * A `0` offset is returned when all the daughter boards have been
         * found. Once all DBs have been found sort them based on position to get
         * the channel offsets for the module.
         */
        while (true) {
            size_t offset = find(tag::db, dbs.size() + 1, false);
            if (offset == 0) {
                break;
            }
            pixie::fixture::db_config db =
                pixie::fixture::get_db_config(get8<int>(offset + 0));
            db.position = get8<int>(offset + 1);
            dbs.push_back(db);
        }
        process_dbs();
    }

    check_dbs();

    int index = 0;
    for (auto db : dbs) {
        auto asm_config = fixture::get_assemble_config(db.prom_id);
        for (int c = 0; c < db.channels; ++c) {
            configs.push_back(asm_config);
            configs.back().index = index;
            ++index;
        }
    }

    num_channels = int(configs.size());

    if (max_channels == 0) {
        max_channels = num_channels;
    }

    if (num_channels > max_channels) {
        throw error(error::code::device_eeprom_failure,
                    "number of channels exceeds max channels: " +
                    std::to_string(num_channels) +
                    " (max: " + std::to_string(max_channels) + ')');
    }

    /*
     * Log the configuration
     */
    xia_log(log::info) << "eeprom: format=" << format << " snum=" << serial_num
                       << " revision=" << revision << " major-revision=" << major_revision
                       << " minor-revision=" << minor_revision
                       << " mod-strike=" << mod_strike << " num-channels=" << num_channels
                       << " crc=0x" << std::hex << crc.value;
    for (auto db : dbs) {
        xia_log(log::info) << "eeprom: db: " << db.label << ": prom-id=" << db.prom_id
                           << " channels=" << db.channels
                           << " position=" << db.position;
    }

    if (num_channels != 0) {
        size_t found_configs = 0;
        while (true) {
            ++found_configs;
            if (found_configs > configs.size()) {
                throw error(
                    error::code::device_eeprom_failure,
                    "daughter board configuration error: missing configs");
            }
            asm_config config = configs[0];
            if (found_configs > 1) {
                auto to_match = found_configs;
                for (int c = 0; c < num_channels; ++c) {
                    if (config != configs[c]) {
                        if (--to_match == 0) {
                            break;
                        }
                        config = configs[c];
                    }
                }
                if (to_match != 0) {
                    break;
                }
            }
            int start = 0;
            bool in = config == configs[0];;
            std::string channels;
            for (int c = 0; c < num_channels; ++c) {
                if (config == configs[c]) {
                    if (!in) {
                        start = c;
                    }
                    in = true;
                } else {
                    if (in) {
                        const int end = config == configs[c] ? c : c - 1;
                        if (!channels.empty()) {
                            channels += ',';
                        }
                        channels += std::to_string(start) + '-' + std::to_string(end);
                    }
                    in = false;
                }
            }
            if (in) {
                const int end = num_channels - 1;
                if (!channels.empty()) {
                    channels += ',';
                }
                channels += std::to_string(start) + '-' + std::to_string(end);
            }
            xia_log(log::info) << "eeprom: channels: " << channels
                               << ": adc-bits=" << config.adc_bits
                               << " adc-msps=" << config.adc_msps
                               << " adc-clk-div=" << config.adc_clk_div
                               << " fpga-clk=" << config.fpga_clk_mhz << "Mhz";
        }
    }
}

void eeprom::process_dbs()
{
    std::sort(dbs.begin(), dbs.end(),
              [](const fixture::db_config& a, const fixture::db_config& b) {
                  return a.position < b.position;
              });
    size_t index = 0;
    for (auto& db : dbs) {
        db.index = index;
        ++index;
    }
}

void eeprom::check_dbs()
{
    /*
     * All DBs must match.
     */
    if (!dbs.empty()) {
        auto matching =
            std::all_of(
                std::begin(dbs), std::end(dbs),
                [prom_id = dbs[0].prom_id](auto& db) {
                    return db.prom_id == prom_id;
                });
        if (!matching) {
            throw error(error::code::device_eeprom_failure,
                        "daughter board configuration error: mixture of DBs");
        }
    }
}

int eeprom::db_find(const int channel) const {
    int index = 0;
    for (unsigned int db = 0; db < dbs.size(); ++db) {
        auto db_config =fixture::get_db_config(dbs[db].prom_id);
        if (channel < (index + db_config.channels)) {
            return db;
        }
        index += db_config.channels;
    }
    return -1;
}

std::string eeprom::db_find_label(const int prom_id) const {
    return fixture::get_db_config(prom_id).label;
}

size_t eeprom::db_channel_base(const size_t index) const {
    if (index < dbs.size()) {
        int base = 0;
        for (size_t db = 0; db < index; ++db) {
            auto db_config = fixture::get_db_config(dbs[db].prom_id);
            base += db_config.channels;
        }
        return base;
    }
    return max_channels;
}

size_t eeprom::db_channel_count(const size_t index) const {
    if (index < dbs.size()) {
        try {
            auto db_config = fixture::get_db_config(dbs[index].prom_id);
            return db_config.channels;
        } catch (...) {
        }
    }
    return max_channels;
}

std::string eeprom::get_string(const tag key, size_t count) {
    auto& desc = lookup(key);
    if (desc.type != string) {
        throw_bad_tag_type(key);
    }
    size_t offset = find(key, count);
    const char* dp = reinterpret_cast<const char*>(data.data()) + offset;
    return std::string(dp, desc.size);
}

int eeprom::get_number(const tag key, size_t count) {
    auto& desc = lookup(key);
    size_t offset = find(key, count);
    int value = 0;
    switch (desc.type) {
        case num32:
            value = get32<int>(offset);
            break;
        case num16:
            value = get16<int>(offset);
            break;
        case num8:
            value = get8<int>(offset);
            break;
        default:
            throw_bad_tag_type(key);
            break;
    }
    return value;
}

double eeprom::get_float(const tag key, size_t count) {
    auto& desc = lookup(key);
    if (desc.type != string) {
        throw_bad_tag_type(key);
    }
    size_t offset = find(key, count);
    return util::numerics::ieee_float(get32<util::numerics::ieee_float::value_type>(offset));
}

mac_addr eeprom::get_mac(const tag key, size_t count) {
    auto& desc = lookup(key);
    if (desc.type != string) {
        throw_bad_tag_type(key);
    }
    size_t offset = find(key, count);
    mac_addr mac;
    for (size_t o = 0; o < mac.size(); o++) {
        mac[o] = data[offset + o];
    }
    return mac;
}

ipv4_addr eeprom::get_ipv4(const tag key, size_t count) {
    auto& desc = lookup(key);
    if (desc.type != string) {
        throw_bad_tag_type(key);
    }
    size_t offset = find(key, count);
    ipv4_addr ip;
    for (size_t o = 0; o < ip.size(); o++) {
        ip[o] = data[offset + o];
    }
    return ip;
}

size_t eeprom::find(const tag key, size_t count, bool throw_error) const {
    if (format >= 2) {
        size_t offset = hdr.size;
        size_t found = 0;
        while (offset < data.size()) {
            tag okey = get8<tag>(offset);
            if (okey == tag::end) {
                break;
            }
            auto& desc = lookup(okey);
            ++offset;
            if (desc.key == key) {
                ++found;
                if (found == count) {
                    return offset;
                }
            }
            offset += desc.size;
        }
    }
    if (throw_error) {
        std::ostringstream oss;
        oss << "tag not found: " << std::hex << int(key) << " count: " << count;
        throw error(error::code::device_eeprom_not_found, oss.str());
    }
    return 0;
}

const element_decs& eeprom::lookup(const tag key) const {
    const auto di = descriptors.find(key);
    if (di == descriptors.end()) {
        std::ostringstream oss;
        oss << "invalid EEPROM tag: " << int(key);
        throw error(error::code::device_eeprom_failure, oss.str());
    }
    return std::get<1>(*di);
}

void eeprom::throw_bad_tag_type(const tag key) {
    std::ostringstream oss;
    oss << "invalid tag type: " << int(key);
    throw error(error::code::device_eeprom_bad_type, oss.str());
}

void create_mibs(const eeprom& prom_) {
    const mib::name_type base = std::string("hw.cfg") + mib::mibsep;
    mib::add_ro_str(base + "model", prom_.model);
    mib::add_ro_int(base + "serial_num", prom_.serial_num);
    mib::add_ro_int(base + "revision", prom_.revision);
    mib::add_ro_int(base + "major_revision", prom_.major_revision);
    mib::add_ro_int(base + "minor_revision", prom_.minor_revision);
    mib::add_ro_int(base + "mod_strike", prom_.mod_strike);
    mib::add_ro_int(base + "num_channels", prom_.num_channels);
    mib::add_ro_int(base + "max_channels", prom_.max_channels);
    for (const auto& ac : prom_.configs) {
        const mib::name_type asm_base =
            base + "chan" + mib::mibsep +
            std::to_string(ac.index) + mib::mibsep;
        mib::add_ro_str(
            asm_base + "fixture", fixture::get_fixture_type_label(ac.fixture));
        mib::add_ro_int(asm_base + "adc_bits", ac.adc_bits);
        mib::add_ro_int(asm_base + "adc_msps", ac.adc_msps);
        mib::add_ro_int(asm_base + "adc_clk_div", ac.adc_clk_div);
        mib::add_ro_int(asm_base + "fpga_clk_mhz", ac.fpga_clk_mhz);
        mib::add_ro_uint(
            asm_base + "max_histogram_length", ac.max_histogram_length);
        mib::add_ro_uint(
            asm_base + "max_adc_trace_length", ac.max_adc_trace_length);
        mib::add_ro_uint(
            asm_base + "max_num_baselines", ac.max_num_baselines);
    }
    for (const auto& db : prom_.dbs) {
        const mib::name_type db_base =
            base + "db" + mib::mibsep +
            std::to_string(db.index) + mib::mibsep;
        mib::add_ro_str(db_base + "label", db.label);
        mib::add_ro_int(db_base + "prom_id", db.prom_id);
        mib::add_ro_int(db_base + "position", db.position);
        mib::add_ro_int(db_base + "serial_num", db.serial_num);
    }
}

void register_eeprom(const eeprom& prom_) {
    prom = std::make_shared<eeprom>(prom_);
}

eeprom_ptr get() {
    return prom;
}

}  // namespace eeprom
}  // namespace pixie
}  // namespace xia
