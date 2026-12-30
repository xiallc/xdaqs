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

/**
 * @brief A General Purpose Tool for XDAQS
 *
 * Named after an all-purpose tool in the Mass Effect video game.
 */

#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <utility>

#include <pixie/error.hpp>
#include <pixie/log.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/io.hpp>

#include <pixie/commands.hpp>
#include <pixie/acq/commands.hpp>
#include <pixie/utils/time.hpp>

#include <xdaqs_version.h>
#include <xdaqs/system.hpp>

#include <omnitool-commands.hpp>
#include <omnitool-sys.hpp>

#include <args/args.hxx>

static void status(xia::command::context& context) {
    auto& opts = context.opts;
    std::ostringstream oss;
    oss << "np";
    opts.status = oss.str();
}

static void initialize(xia::command::context& ) {
}

static void probe(xia::command::context& ) {
}

static void help_output(std::ostream& out) {
    auto ci = xia::command::find_command("/util/help");
    if (xia::command::valid_command(ci)) {
        const xia::command::definition& cmd = *ci;
        out << "  COMMANDS:" << std::endl;
        out << "      " << cmd.name << " - " << cmd.help << std::endl
            << "        eg '-- help -l'" << std::endl
            << std::endl;
    } else {
        out << "  No help found; please report to XIA" << std::endl;
    }
}

using args_parser = args::ArgumentParser;
using args_group = args::Group;
using args_help_flag = args::HelpFlag;
using args_flag = args::Flag;
using args_int_flag = args::ValueFlag<int>;
using args_size_flag = args::ValueFlag<size_t>;
using args_string_flag = args::ValueFlag<std::string>;
using args_strings_flag = args::ValueFlagList<std::string>;
using args_positional_list = args::PositionalList<xia::command::argument>;

int main(int argc, char* argv[]) {
  //xia::command::register_commands();
  //xia::sys::register_commands();

    args_parser parser("XIA SPS OmniTool ");

    parser.helpParams.addDefault = true;
    parser.helpParams.addChoices = true;

    args_group option_group(parser, "Options");
    args_help_flag help(option_group, "help", "Display this help menu", {'h', "help"});
    args_flag quiet_flag(
        option_group, "quiet_flag", "Quiet output", {'q', "quiet"},
        false);
    args_flag throw_unhandled_flag(
        option_group, "throw_unhandled_flag",
        "Throw an unhandled exception, it will detail the exception",
        {'t', "throw-unhandled"}, false);
    args_string_flag log_file_flag(
        option_group, "log_file_flag",
        "Operational log file. Use `stdout` for the console.", {'l', "log"});
    args_string_flag log_level_flag(
        option_group, "log_level_flag", "Set the logging level (off, error, warning, info, debug)",
        {'L', "log-level"});
    args_string_flag out_file_flag(
        option_group, "out_file_flag",
        "Output file. Default is the console.", {'o', "output"});
    args_string_flag cmd_file_flag(
        option_group, "cmd_file_flag",
        "File of commands to execute.", {'c', "cmd"});
    args_string_flag cmd_path(
        option_group, "cmd_path",
        "Command search path (':' separated) prepended to the default path, default: '/util'.",
        {'p', "path"});
    args_flag no_execute(
        option_group, "no_execute", "Parse the command but do not execute.",
        {'n', "no-execute"});

    args_group command_group(parser, "Commands");
    args_positional_list args_cmds(
        command_group, "commands",
        "Commands to be performed in order. Prefix with '--'. "
        "The command 'help' lists the available commands.");

    try {
        parser.ParseCLI(argc, argv);
    } catch (args::Help& help) {
        std::cout << help.what() << std::endl;
        std::cout << parser;
        help_output(std::cout);
        return EXIT_SUCCESS;
    } catch (args::Error& e) {
        std::cout << e.what() << std::endl;
        std::cout << parser;
        help_output(std::cout);
        return EXIT_FAILURE;
    }

    try {
        xia::util::time::timepoint run;
        run.start();

        /*
         * Load the system default configuration
         */
        xia::pixie::system::config::load_overlay(
            std::string(xdaqs::system::get_default_config()));

        std::string log;
        if (log_file_flag) {
            log = args::get(log_file_flag);
        } else {
            log = "xdaqs-omnitool.log";
        }

        xia::logging::start("log", log, false);
        auto log_level = xia::log::info;
        if (log_level_flag) {
            std::string level = args::get(log_level_flag);
            if (level == "off") {
                log_level = xia::log::off;
            } else if  (level == "error") {
                log_level = xia::log::error;
            } else if  (level == "warning") {
                log_level = xia::log::warning;
            } else if  (level == "info") {
                log_level = xia::log::info;
            } else if  (level == "debug") {
                log_level = xia::log::debug;
            } else {
                throw std::runtime_error("invalid log level: " + level);
            }
        } else {
            xia::logging::set_level();
            log_level = xia::logging::get_logging_level();
        }
        xia::logging::set_level(log_level);
        xia::logging::set_level("log", log_level);
        xia::logging::configure_mib();

        xia_log(xia::log::info) << "XIA Omnitool - XDAQS v" XDAQS_VERSION;

        std::ostream* out = &std::cout;
        std::ofstream output;
        if (out_file_flag) {
            std::string outfile = args::get(out_file_flag);
            output.open(outfile);
            if (!output) {
                throw std::runtime_error("cannot open: " + outfile);
            }
            out = &output;
        }

        xia::command::session_options session_opts(*out);
        session_opts.verbose = !args::get(quiet_flag);

        xia::command::arguments cmds;
        for (auto& cmd : args_cmds) {
            cmds.push_back(cmd);
        }
        if (cmd_file_flag) {
            cmds.push_back("script");
            cmds.push_back(args::get(cmd_file_flag));
        }

        /*
         * Default path is /util and users can prepend a path, for example:
         *   /crate:/module
         */
        session_opts.path = {"/util"};
        if (cmd_path) {
            xia::util::string::strings user_path;
            xia::util::string::split(user_path, args::get(cmd_path), ':');
            session_opts.path.insert(
                session_opts.path.begin(), user_path.begin(), user_path.end());
        }

        session_opts.ops.set(
            "status", [](xia::command::context& context) {
                status(context);
            }, false);
        session_opts.ops.set(
            "init", [](xia::command::context& context) {
                initialize(context);
            }, true);
        session_opts.ops.set(
            "probe", [](xia::command::context& context) {
                probe(context);
            }, true);

        /*
         * Set the root to the current working directory.
         */
        session_opts.root = std::filesystem::current_path().string();

        /*
         * Execute the command or just list them for debugging.
         */
        bool execute = !args::get(no_execute);

        /*
         * By default, run the shell if the user passes no options.
         */
        if (cmds.empty()) {
            cmds.push_back("shell");
        }

        /*
         * Execute the commands as a batch.
         */
        xia::command::batch batch;
        batch.parse(cmds, session_opts.path);
        if (execute) {
            batch.execute(session_opts);
        } else {
            batch.report(*out);
        }

        run.end();
        if (session_opts.verbose) {
            *out << "run time=" << run << std::endl;
        }
    } catch (xia::pixie::error::error& e) {
        xia_log(xia::log::error) << e;
        std::cerr << e << std::endl;
        return e.return_code();
    } catch (std::exception& e) {
        xia_log(xia::log::error) << e.what();
        std::cerr << "error: " << e.what() << std::endl;
        return xia::pixie::error::api_result_unknown_error();
    } catch (...) {
        if (args::get(throw_unhandled_flag)) {
            throw;
        }
        xia_log(xia::log::error) << "unknown error: unhandled exception";
        std::cerr << "error: unknown error: unhandled exception" << std::endl;
        return xia::pixie::error::api_result_unknown_error();
    }

    return EXIT_SUCCESS;
}
