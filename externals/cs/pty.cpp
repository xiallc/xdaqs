/*
 * Copyright (C) 2025 Contemporary Software Pty Ltd
 * All rights reserved.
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

#include <algorithm>
#include <chrono>
#include <cstring>
#include <stdexcept>
#include <thread>

#include <cs/pty.hpp>

#include <termios.h>
#include <rtems/termiosdevice.h>
#include <rtems/termiostypes.h>

namespace cs {
namespace pty {
using device_ptr = device*;

static device& dev_context_to_pty(termios_dev_context_ptr context) {
    return *reinterpret_cast<device_ptr>(context);
}

static bool pty_init(
    termios_tty_ptr tty, termios_dev_context_ptr context,
    termios_ptr , rtems_libio_open_close_args_t* ) {
    auto& pty = dev_context_to_pty(context);
    pty.tty = tty;
    return true;
}

static void pty_fini(
    termios_tty_ptr , termios_dev_context_ptr ,
    rtems_libio_open_close_args_t* ) {
}

static int pty_read(termios_dev_context_ptr context) {
    auto& pty = dev_context_to_pty(context);
    auto ch = pty.pty_read();
    if (ch < 0) {
        /* Unfortunately, there is no way of passing an EOF condition
         * through the termios driver. Hence, we resort to an ugly
         * hack. Setting cindex > ccount causes the termios driver to
         * return a read count of '0' which is what we want here. We
         * leave 'errno' untouched.
         *
         * Copyright (c) 2001 Fernando Ruiz Casas <fruizcasas@gmail.com>
         *  See RTEMS cpukit/telnetd/pty.c
         */
        pty.tty->cindex = pty.tty->ccount + 1;
        return pty.tty->termios.c_cc[VEOF];
    }
    return ch;
}

static void pty_write(
    termios_dev_context_ptr context, const char* data, size_t len) {
    auto& pty = dev_context_to_pty(context);
    if (pty.writer) {
        pty.writer(data, len);
    }
}

static bool pty_set_attributes(
    termios_dev_context_ptr , consttermios_ptr ) {
    return true;
}

static int pty_ioctl(
    termios_dev_context_ptr , ioctl_command_t , void* ) {
    return -1;
}

static const rtems_termios_device_handler pty_handlers = {
    .first_open = pty_init,
    .last_close = pty_fini,
    .poll_read = pty_read,
    .write = pty_write,
    .set_attributes = pty_set_attributes,
    .ioctl = pty_ioctl,
    .mode = TERMIOS_POLLED
};


stdio::stdio() {
    reset();
}

stdio::stdio(const stdio& orig) : in(orig.in), out(orig.out), err(orig.err) {
}

bool stdio::is_open() const {
    return in != nullptr || out != nullptr || err != nullptr;
}

bool stdio::open(const std::string& dev) {
    in = fopen(dev.c_str(), "r+");
    if (in == nullptr) {
        return false;
    }
    out = fopen(dev.c_str(), "a");
    if (out == nullptr) {
        return false;
    }
    err = fopen(dev.c_str(), "a");
    if (err == nullptr) {
        return false;
    }
    return true;
}

void stdio::close() {
    if (in != nullptr) {
        fclose(in);
    }
    if (out != nullptr) {
        fclose(out);
    }
    if (err != nullptr) {
        fclose(err);
    }
    reset();
}

void stdio::reset() {
    in = nullptr;
    out = nullptr;
    err = nullptr;
}

stdio& stdio::operator=(const stdio& from) {
    in = from.in;
    out = from.out;
    err = from.err;
    return *this;
}

device::device()
    : dev_open(false), termios_waiter(lock), pty_waiter(lock), level(0) {
    std::memset(&context, 0, sizeof(context));
}

device::~device() {
    /* maybe unlink the device node? Also stdio can be open? */
    {
        lock_guard guard(lock);
        dev_open = false;
        termios_waiter.notify();
    }
    using namespace std::chrono_literals;
    std::this_thread::sleep_for(1ms);
    lock_guard guard(lock);
}

void device::create(const std::string& path_, const size_t buffer_size) {
    lock_guard guard(lock);
    if (!path.empty()) {
        throw std::runtime_error(
            std::string("cs: pty: create: already exists: ") + path);
    }
    path = path_;
    auto sc =
        rtems_termios_device_install(
            path.c_str(), &pty_handlers, nullptr, &context);
    if (sc != RTEMS_SUCCESSFUL) {
        path.clear();
        throw std::runtime_error(
            std::string("cs: pty: termios init: ") +
            path + ": " + rtems_status_text(sc));
    }
    buffer.resize(buffer_size);
}

bool device::open(stdio& io) {
    lock_guard guard(lock);
    if (io.is_open() || path.empty() || dev_open) {
        return false;
    }
    dev_open = io.open(path);
    if (dev_open) {
        /* Make a raw terminal, Linux Manuals */
        struct termios term;
        if (tcgetattr(fileno(io.in), &term) == 0) {
            term.c_iflag &=
                ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR |
                  IGNCR | ICRNL | IXON);
            term.c_oflag &= ~OPOST;
            term.c_oflag |= (OPOST | ONLCR);
            term.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
            term.c_cflag |= CLOCAL | CREAD;
            term.c_cc[VMIN]  = 1;
            term.c_cc[VTIME] = 0;
            if (tcsetattr(fileno(io.in), TCSADRAIN, &term) < 0) {
                io.close();
                dev_open = false;
            }
        }
    }
    return dev_open;
}

void device::close(stdio& io) {
    lock_guard guard(lock);
    if (dev_open) {
        dev_open = false;
        io.close();
        termios_waiter.notify();
    }
}

bool device::is_installed() {
    lock_guard guard(lock);
    return !path.empty();
}

bool device::is_open() {
    lock_guard guard(lock);
    return dev_open;
}

void device::pty_read_input(const void* data, size_t len) {
    lock_guard guard(lock);
    if (dev_open) {
        size_t in = 0;
        while (in < len) {
            if (level == buffer.size()) {
                pty_waiter.wait(100);
                if (!dev_open) {
                    return;
                }
            }
            if (level < buffer.size()) {
                /* Edge trigger termios */
                bool notify = level == 0;
                size_t amount = std::min(len, buffer.size() - level);
                std::memcpy(
                    buffer.data() + level,
                    static_cast<const char*>(data) + in,
                    amount);
                in += amount;
                level += amount;
                if (notify) {
                    termios_waiter.notify();
                }
            }
        }
    }
}

int device::pty_read() {
    lock_guard guard(lock);
    int ch = -1;
    if (dev_open) {
        while (level == 0) {
            termios_waiter.wait(100);
            if (!dev_open) {
                return -1;
            }
        }
        ch = static_cast<int>(buffer[0]);
        if (level == buffer.size()) {
            pty_waiter.notify();
        }
        --level;
        if (level > 0) {
            /* Moving the data down is simpler than a ring buffer */
            std::memmove(buffer.data(), buffer.data() + 1, level);
        }
    }
    return ch;
}
}  // namespace pty
}  // namespace cs
