/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2023 XIA LLC, All rights reserved.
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
#include <fstream>
#include <mutex>

#include <string.h>

#include <pixie/commands.hpp>
#include <pixie/system.hpp>
#include <pixie/thread.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/path.hpp>

#include <crossline/crossline.h>

/*
 * RTEMS specific work around to handling redirected output
 */
#ifdef __rtems__
#include <ext/stdio_filebuf.h>
#else
#include <xdaqs_version.h>
#endif /* __rtems__ */

namespace xia {
namespace command {
namespace sysconfig {
    using namespace pixie::system::config;
}
/*
 * Commands are registered at start up.
 */
using definitions_ptr = std::unique_ptr<definitions>;
using group = std::vector<std::string>;

struct command_data {
    group groups;
    definitions cmds;
};

static command_data_ptr cmd_data;

named_operations::operation::operation(
    operation_func& handler_, bool run_once_)
    : run_once(run_once_), handler(handler_) {}

named_operations::operation::operation(const named_operations::operation& orig)
    : run_once(orig.run_once), handler(orig.handler) {}

named_operations::operation::operation() : run_once(false) {}

named_operations::operation& named_operations::operation::operator=(
    const named_operations::operation& orig) {
    /*
     * The once flag cannot be moved or copied so ignore it. This lets
     * the asignment to the map work without error.
     */
    run_once = orig.run_once;
    handler = orig.handler;
    return *this;
}

void named_operations::operation::run(context& context_) {
    /*
     * Provide a context for the call once to run the handler
     * function.
     */
    if (run_once) {
        std::call_once(done, [&self = *this, &context_]() {
            self.handler(context_);
        });
    } else {
        handler(context_);
    }
}

named_operations::named_operations() {
    set("none", [](context& ){}, true);
}

void named_operations::set(
    const std::string& name, operation_func func, bool run_once) {
    auto check = ops.find(name);
    if (check != ops.end()) {
        throw std::runtime_error("operation already registered: " + name);
    }
    ops[name] = operation({func, run_once});
}

void named_operations::run(const std::string& name, context& context_) {
    auto opi = ops.find(name);
    if (opi == ops.end()) {
        throw std::runtime_error("invalid operation: " + name);
    }
    auto& op = std::get<1>(*opi);
    op.run(context_);
}

session_options::session_options(std::ostream& out_)
    : verbose(false), out(out_), command_depth(0) {}

std::string definition::formatted_help(const bool long_opt, const size_t max) const {
    std::ostringstream oss;
    if (long_opt) {
        oss << ' '<< std::left << name << ": "
            << std::endl
            << "  " << help << std::endl;
        if (min_args == max_args) {
            if (min_args == 0) {
                oss << "   - no arguments";
            } else {
                oss << "   - requires " << min_args << " argument";
                if (min_args > 1) {
                    oss << 's';
                }
            }
        } else if (min_args < max_args) {
            oss << "   - requires " << min_args << " to " << max_args << " arguments ";
        } else {
            throw std::runtime_error("invalid command args range: " + name);
        }
        oss << std::endl
            << "     # " << name << ' ' << help_cmd << std::endl;
    } else {
        oss << ' ' << std::left << std::setw(max + 1) << name
            << " - " << help
            << std::endl;
    }
    return oss.str();
}

command::command(const definition& cmd) : def(cmd) {}

void command::parse(arguments_iter& ai, arguments_iter& ae) {
    bool flags_done = false;
    while (ai != ae) {
        auto& arg = *ai;
        if (arg[0] != '-' || util::string::check_number(arg.substr(1))) {
            break;
        }
        ++ai;
        if (arg[0] == '-' && arg[1] == '-') {
            flags_done = true;
            break;
        }
        auto is_arg_option = [&arg](auto& o) {
            return util::string::starts_with(arg, std::get<0>(o));
        };
        auto doi = std::find_if(def.opts.begin(), def.opts.end(), is_arg_option);
        if (doi == def.opts.end()) {
            throw std::runtime_error(
                "option (" + arg + ") argument not found: " + def.name);
        }
        auto& opt_switch = std::get<0>(*doi);
        auto opt_arg = !std::get<1>(*doi).empty();
        auto is_option = [&opt_switch](auto& o) {
            return opt_switch == std::get<0>(o);
        };
        auto oi = std::find_if(opts.begin(), opts.end(), is_option);
        if (oi != opts.end()) {
            throw std::runtime_error(
                "command option used more than once: " +
                opt_switch + " (" + def.name + ')');
        }
        if (opt_arg) {
            if (ai == ae || (*ai)[0] == '-') {
                throw std::runtime_error(
                    "option (" + opt_switch + ") argument not found: " + def.name);
            }
            opts.push_back({opt_switch, *ai++});
        } else {
            opts.push_back({arg, "true"});
        }
    }
    while (ai != ae) {
        auto& arg = *ai++;
        if (arg[0] == '-' && !flags_done) {
            if (util::string::check_number(arg.substr(1))) {
                args.push_back(arg);
            } else {
                throw std::runtime_error("command option after argument: " + def.name);
            }
        } else {
            args.push_back(arg);
        }
    }
    if (args.size() < def.min_args) {
        throw std::runtime_error("not enough arguments: " + def.name);
    }
    if (args.size() > def.max_args) {
        throw std::runtime_error("too many arguments: " + def.name);
    }
    while (args.size() < def.max_args) {
        args.push_back({});
    }
}

 std::string command::get_arg() {
    if (args.empty()) {
        throw std::runtime_error("no arguments to get: " + def.name);
    }
    std::string arg = args.front();
    args.erase(args.begin());
    return arg;
}

bool command::has_arg() const {
    return !args.empty();
}

std::string command::get_option(const argument& opt) const {
    auto is_option = [&opt](auto& o) {
        return opt == std::get<0>(o);
    };
    auto oi = std::find_if(opts.begin(), opts.end(), is_option);
    if (oi == opts.end()) {
        auto odef = std::find_if(def.opts.begin(), def.opts.end(), is_option);
        if (odef == def.opts.end()) {
            throw std::runtime_error("invalid option to get: " + opt + " (" + def.name + ')');
        }
    }
    std::string opt_arg;
    if (oi != opts.end()) {
        opt_arg = std::get<1>(*oi);
    }
    return opt_arg;
}

bool command::option_true(const std::string& opt) const {
    return opt == "true";
}

void command::run(xia::command::context& context) {
    def.call(context);
}

batch::batch(const bool command_per_line_) : command_per_line(command_per_line_) {
}

void batch::clear() {
    cmds.clear();
}

void batch::parse(arguments& args, const paths& path) {
    auto ai = args.begin();
    while (ai != args.end()) {
        auto the_cmd = find_command(*ai, path);
        if (the_cmd == no_command()) {
            throw std::runtime_error("invalid command: " + *ai);
        }
        ++ai;
        command cmd(*the_cmd);
        size_t forced = cmd.def.forced;
        auto ae = ai;
        if (command_per_line) {
            ae = args.end();
        } else {
            while (ae != args.end()) {
                if (forced == 0) {
                    auto next_cmd = find_command(*ae, path);
                    if (next_cmd != no_command()) {
                        break;
                    }
                } else {
                    --forced;
                }
                ++ae;
            }
        }
        cmd.parse(ai, ae);
        cmds.push_back(cmd);
    }
}

void batch::execute(session_options& opts) {
    ++opts.command_depth;
    for (auto& cmd : cmds) {
        xia::command::context context(opts, cmd);
        for (auto& op : cmd.def.preconds) {
            opts.ops.run(op, context);
        }
        cmd.run(context);
    }
    --opts.command_depth;
}

void batch::report(std::ostream& out) {
    out << "Total: " << cmds.size() << std::endl;
    size_t count = 0;
    for (auto& cmd : cmds) {
        out << std::setw(4) << ++count
            << ' ' << cmd.def.name
            << " (" << cmd.def.group << ')' << std::endl
            << "      args: total: " << cmd.args.size()
            << " (max=" << cmd.def.max_args
            << ", min=" << cmd.def.min_args
            << ", forced=" << cmd.def.forced << ')' << std::endl;
        size_t arg_count = 0;
        for (auto& arg : cmd.args) {
            out << "      " << std::setw(2) << ++arg_count << ": ";
            if (arg.empty()) {
                out << "  <empty>";
            } else {
                out << arg;
            }
            out << std::endl;
        }
        out << "      options: total: " << cmd.opts.size() << std::endl;
        size_t opt_count = 0;
        for (auto opt : cmd.opts) {
            out << "      " << std::setw(2) << ++opt_count
                << ": " << std::get<0>(opt) << ' ' << std::get<1>(opt) << std::endl;
        }
    }
}

completion_entry::completion_entry(
    node type_, const std::string& name_, const std::string& group_,
    const std::string& help_, const std::string& path_)
    : type(type_), name(name_), group(group_), help(help_), path(path_), count(1) {
}

bool completion_entry::isdir() const {
    return type == node::directory;
}

bool completion_entry::iscommand() const {
    return type == node::command;
}

static bool is_last_char_a_space(const char* buf) {
    auto len = ::strnlen(buf, 256);
    if (len > 0) {
        return buf[len - 1] == ' ';
    }
    return false;
}

completion::completion(const char* buf)
    : incomplete(!is_last_char_a_space(buf)) {
    util::string::split(args, buf);
}

bool completion::partial_match(
    const std::string& name, const std::string& cmd) const {
    return name.size() != cmd.size() && util::string::starts_with(name, cmd);
};

definitions::const_iterator no_command() {
    return cmd_data->cmds.end();
}


bool valid_command(definitions::const_iterator cdi) {
    return cdi != no_command();
}

definitions::const_iterator find_command(const argument& arg) {
    for (definitions::const_iterator cdi = cmd_data->cmds.begin();
         cdi != cmd_data->cmds.end();
         ++cdi) {
        const auto& def = *cdi;
        if (def.name == arg) {
            return cdi;
        }
    }
    return no_command();
}

definitions::const_iterator find_command(
    const argument& arg, const paths& path) {
    auto ci = find_command(arg);
    if (valid_command(ci)) {
        return ci;
    }
    for (auto& dir : path) {
        auto dci = find_command(dir + '/' + arg);
        if (dir == "/") {
            dci = find_command(dir + arg);
        }
        if (valid_command(dci)) {
            return dci;
        }
    }
    return no_command();
}

void load_commands(const std::string& name, arguments& cmds) {
    std::ifstream in(name);
    if (!in) {
        throw std::runtime_error(
            std::string("command file open: ") + name + ": " +
            strerror_clean(errno));
    }
    std::string line;
    while (std::getline(in, line)) {
        util::string::replace(line, '\r', ' ');
        util::string::replace(line, '\t', ' ');
        util::string::strings sc;
        util::string::split(sc, line);
        if (!sc.empty()) {
            cmds.insert(std::end(cmds), std::begin(sc), std::end(sc));
        }
    }
}

void list_commands(const std::string& path, completion_entries& entries) {
    /*
     * Spliting is not fast but simple. If this is a performance issue
     * we can look at faster ways to do this.
     */
    util::string::strings path_parts;
    util::string::split(path_parts, path, '/');
    bool path_found = false;
    for (auto& cmd : cmd_data->cmds) {
        util::string::strings cmd_parts;
        util::string::split(cmd_parts, cmd.name, '/');
        if (path_parts.size() < cmd_parts.size()) {
            bool match = true;
            for (size_t p = 0; p < path_parts.size(); ++p) {
                if (path_parts[p] != cmd_parts[p]) {
                    match = false;
                    break;
                }
            }
            if (!match) {
                continue;
            }
            path_found = true;
            auto& name = cmd_parts[path_parts.size()];
            bool found = false;
            for (auto& entry : entries) {
                if (entry.name == name) {
                    ++entry.count;
                    found = true;
                    break;
                }
            }
            if (!found) {
                auto type = completion_entry::node::command;
                std::string help;
                if (cmd_parts.size() > path_parts.size() + 1) {
                    type = completion_entry::node::directory;
                    help = "more commands...";
                } else {
                    help = cmd.help + " - " +
                        util::path::basename(cmd.name) + ' ' +
                        cmd.help_cmd;
                }
                entries.push_back({type, name, cmd.group, help, path});
            }
        }
    }
    if (!path_found) {
        throw std::runtime_error(
            std::string("path not found: ") + path);
     }
    std::sort(entries.begin(), entries.end(), [](auto& a, auto& b) {
        return a.name < b.name;
    });
}

command_handler_decl(help);
static const definition help_cmd = {
    true,
    "Utilities", "/util/help",
    command_handers(help),
    {"none"},
    0, 1, 1,
    {command_opt_decl("l")},
    "[-l] [command]",
    "Command specific help. Add '-l' to list all commands"
};

command_handler_decl(shell);
static const definition shell_cmd = {
    true,
    "Utilities", "/util/shell",
    command_handers(shell),
    {"init"},
    0, 0, 0,
    {},
    "",
    "start an interactive shell session"
};

command_handler_decl(wait);
static const definition wait_cmd = {
    true,
    "Utilities", "/util/wait",
    command_handers(wait),
    {"none"},
    1, 1, 0,
    {},
    "msecs",
    "wait a number of msecs; add 's' for seconds and 'm' for minutes"
};

static registar help_register(help_cmd);
static registar shell_register(shell_cmd);
static registar wait_register(wait_cmd);

void help(xia::command::context& context) {
    auto long_opt = context.cmd.get_option("-l");
    context.opts.out << "Command help:" << std::endl
                     << " 1. Command options and argument are required in the order help reports."
                     << std::endl
                     << " 2. Command options are '-' and flag, eg '-x', or option switch and argument, eg '-d 0'."
                     << std::endl
                     << " 3. Any command with its own options must be directly preceded by --:"
                     << std::endl
                     << "     eg 'omnitool -q -- acq/var -x -C 0'"
                     << std::endl
                     << " 4. 'modules(s)' and 'channel(s)' can be a number or series:"
                     << std::endl
                     << "     eg '0' or '3,4,6' or '3,4-5,10,20-22'" << std::endl;
    auto help_opt = context.cmd.get_arg();
    auto mi = std::max_element(
        cmd_data->cmds.begin(), cmd_data->cmds.end(),
        [](auto& a, auto& b) {
            return a.name.size() < b.name.size();
        });
    size_t max = (*mi).name.size();
    if (!help_opt.empty()) {
        auto is_command = [&help_opt](auto& cmd) {
            if (help_opt == cmd.name) { return true; }
            auto n = cmd.name.rfind('/');
            if (n != std::string::npos) {
                return cmd.name.compare(n + 1, cmd.name.size() - n, help_opt) == 0;
            }
            return false;
        };
        auto ci = std::find_if(
            cmd_data->cmds.begin(), cmd_data->cmds.end(), is_command);
        if (ci == cmd_data->cmds.end()) {
            context.opts.out << "error: command not found: " << help_opt << std::endl;
        } else {
            context.opts.out << (*ci).formatted_help(true, max);
        }
    } else {
        for (auto& group : cmd_data->groups) {
            context.opts.out << group << ':' << std::endl;
            for (auto& cmd : cmd_data->cmds) {
                if (cmd.group == group) {
                    context.opts.out << cmd.formatted_help(long_opt == "true", max);
                }
            }
        }
    }
}

void help_comp(context& context, completion& completions) {
    if (completions.argc() == 1 && !completions.incomplete) {
        completions.add(
            {completion_entry::node::argument, "-l", context.cmd.def.name, "", "-l"});
        for (auto& cmd : cmd_data->cmds) {
            completions.add({completion_entry::node::argument, cmd.name, cmd.group, "", cmd.name});
        }
    } else if (completions.argc() >= 2) {
        auto& user_cmd = completions.argv(completions.argc() - 1);
        for (auto& cmd : cmd_data->cmds) {
            if (completions.partial_match(cmd.name, user_cmd)) {
                completions.add({completion_entry::node::command,
                    cmd.name, cmd.group, "", cmd.name});
            }
        }
    }
}

struct shell_session {
    using arguments = util::string::strings;

    static const size_t buffer_size = 256;

    char buffer[buffer_size];

    context& context_;

    arguments args;
    batch cmd_set;
    bool running;
    std::string path;
    std::string prompt;

    shell_session(context& context_);
    ~shell_session();

    void clear();
    void make_prompt();

    void execute();

    void get_completions(completion& completions);

    bool builtins();
    void builtin_completions(completion& completions);

    void builtin_path_completion(completion& completions,
        std::string cmd, completion_entry completion);

    bool builtin_ls();
    void builtin_ls_completion(completion& completions);
    bool builtin_cd();
    void builtin_cd_completion(completion& completions);

    void command_completions(completion& completions);
    void command_path_completion(completion& completions);
};

shell_session::shell_session(context& context__)
    : context_(context__), running(true), path("/") {
    clear();
    xia_log(xia::log::info) << "shell: start";
}

shell_session::~shell_session() {
    xia_log(xia::log::info) << "shell: end";
}

void shell_session::clear() {
    std::memset(&buffer[0], 0, buffer_size);
}

void shell_session::make_prompt() {
    context_.opts.ops.run("status", context_);
    prompt = "[" + context_.opts.status + "] " + path + " # ";
}

void shell_session::execute() {
    util::string::split(args, buffer);
    if (running && !args.empty()) {
        xia_log(xia::log::info) << "shell: cmd: " << buffer;
        using error = pixie::error::error;
        auto& out = context_.opts.out;
        try {
            if (!builtins()) {
                auto& cmd = args[0];
                paths search_path;
                if (!cmd.empty() && cmd[0] != '/') {
                    search_path.push_back(path);
                }
                search_path.insert(
                    search_path.end(), context_.opts.path.begin(),
                    context_.opts.path.end());
                cmd_set.clear();
                cmd_set.parse(args, search_path);
                cmd_set.execute(context_.opts);
            }
        } catch (error& e) {
            xia_log(xia::log::error) << e;
            out << e << std::endl;
        } catch (std::exception& e) {
            xia_log(xia::log::error) << e.what();
            out << "error: " << e.what() << std::endl;
        } catch (...) {
            throw;
        }
    }
}

void shell_session::get_completions(completion& completions) {
    builtin_completions(completions);
    command_completions(completions);
    command_path_completion(completions);

    completion_entries entries;
    for (auto& search_path : context_.opts.path) {
        list_commands(search_path, entries);
    }

    for (auto& entry : entries) {
        if (completions.no_args() ||
            (!entry.isdir() &&
             completions.partial_match(entry.name, completions.argv(0)))) {
            completions.add(entry);
        }
    }
}

bool shell_session::builtins() {
    bool r = false;
    if (!args.empty()) {
        auto& out = context_.opts.out;
        if (args[0] == "builtins") {
            out << "shell builtins:" << std::endl
                << " ls   : list commands in the command directory" << std::endl
                << " cd   : change command directory" << std::endl
                << " pwd  : present working comment directory" << std::endl
                << " exit : exit the shell" << std::endl;
            r = true;
        } else if (args[0] == "ls") {
            r = builtin_ls();;
        } else if (args[0] == "cd") {
            r = builtin_cd();;
        } else if (args[0] == "pwd") {
            out << path << std::endl;
            r = true;
        } else if (args[0] == "exit") {
            running = false;
            r = true;
        }
    }
    return r;
}

void shell_session::builtin_completions(completion& completions) {
    builtin_ls_completion(completions);
    builtin_cd_completion(completions);
    if (completions.argc() == 1 && completions.incomplete) {
        auto& cmd = completions.argv(0);
        if (completions.partial_match("builtins", cmd)) {
            completions.add(
                {completion_entry::node::command, "builtins", "Shell",
                 "builtins help - builtins", "builtins"});
        } else if (completions.partial_match("pwd", cmd)) {
            completions.add(
                {completion_entry::node::command, "pwd", "Shell",
                 "current command directory - pwd", "pwd"});
        } else if (completions.partial_match("exit", cmd)) {
            completions.add(
                {completion_entry::node::command, "exit", "Shell",
                 "exit the current shell session - exit", "exit"});
        }
    } else if (completions.argc() == 0) {
        completions.add(
            {completion_entry::node::command, "builtins", "Shell",
             "builtins help - builtins", "builtins"});
        completions.add(
            {completion_entry::node::command, "pwd", "Shell",
             "current command directory - pwd", "pwd"});
        completions.add(
            {completion_entry::node::command, "exit", "Shell",
             "exit the current shell session - exit", "exit"});
    }
}

void shell_session::builtin_path_completion(
    completion& completions, std::string cmd,
    completion_entry completion) {

    if (completions.argc() == 0) {
        completions.add(completion);
    } else {
        auto& user_cmd = completions.argv(0);
        if (completions.argc() == 1 &&
            completions.partial_match(cmd, user_cmd)) {
            completions.add(completion);
        } else if (user_cmd == cmd &&
            (completions.argc() != 1 || !completions.incomplete)) {
            std::string dir_path = path;
            std::string dir;
            if (completions.argc() == 2) {
                auto& arg = completions.argv(1);
                if (arg.find('/') != std::string::npos) {
                    dir_path = util::path::dirname(arg);
                    if (dir_path[0] != '/') {
                        dir_path = path + '/' + dir_path;
                    }
                }
                dir = util::path::basename(arg);
            }
            completion_entries entries;
            list_commands(dir_path, entries);
            for (auto& entry : entries) {
                if (entry.isdir() &&
                    (dir.empty() ||
                     completions.partial_match(entry.name, dir))) {
                    completions.add(entry);
                }
            }
        }
    }
}

void shell_session::command_path_completion(completion& completions) {
    if (completions.argc() == 0) {
        completion_entries entries;
        list_commands(path, entries);
        for (auto& entry : entries) {
            completions.add(entry);
        }
    } else if (completions.argc() == 1 && completions.incomplete) {
        auto& user_cmd = completions.argv(0);
        std::string dir_path = path;
        std::string dir;
        if (user_cmd.find('/') != std::string::npos) {
            dir_path = util::path::dirname(user_cmd);
            if (dir_path[0] != '/') {
                dir_path = path + '/' + dir_path;
            }
        }
        dir = util::path::basename(user_cmd);
        completion_entries entries;
        list_commands(dir_path, entries);
        for (auto& entry : entries) {
            if (completions.partial_match(entry.name, dir)) {
                completions.add(entry);
            }
        }
    }
}

bool shell_session::builtin_ls() {
    paths search_paths;
    bool list_long = false;
    if (args.size() > 1) {
        for (size_t a = 1; a < args.size(); ++a) {
            if (args[a][0] == '-') {
                if (args[a] == "-l") {
                    list_long = true;
                } else {
                    throw std::runtime_error(
                        std::string("invalid option: ") + args[a]);
                }
            } else {
                if (args[a][0] == '/') {
                    search_paths.push_back(args[a]);
                } else {
                    const char* sep = "/";
                    if (path == "/") {
                        sep = "";
                    }
                    search_paths.push_back(path + sep + args[a]);
                }
            }
        }
    }
    if (search_paths.empty()) {
        search_paths.push_back(path);
    }
    completion_entries entries;
    for (auto& search_path : search_paths) {
        list_commands(search_path, entries);
    }
    auto& out = context_.opts.out;
    util::io::ostream_guard oguard(out);
    out << "total: " << entries.size() << std::endl;
    if (list_long) {
        for (auto& entry : entries) {
            char t = entry.type == completion_entry::node::directory ? 'd' : 'c';
            out << std::right << std::setw(4) << entry.count
                << ' ' << t << ' '
                << std::left << entry.name << std::endl;
        }
    } else if (!entries.empty()) {
        auto mi = std::max_element(
            entries.begin(), entries.end(), [](auto& a, auto& b) {
                return a.name.size() < b.name.size();
            });
        const size_t max = std::max(size_t(10), (*mi).name.size()) + 2;
        size_t at = 0;
        out << std::left;
        for (auto& entry : entries) {
            out << std::setw(max) << entry.name;
            at += max;
            if (at > 80) {
                out << std::endl;
                at = 0;
            }
        }
        if (at > 0) {
            out << std::endl;
        }
    }
    return true;
}

void shell_session::builtin_ls_completion(completion& completions) {
    builtin_path_completion(completions, "ls",
            {completion_entry::node::command, "ls", "Shell",
             "list command directory - ls [-l] [path..]", "ls"});
}

bool shell_session::builtin_cd() {
    if (args.size() == 1) {
        path = "/";
    } else if (args.size() == 2) {
        std::string new_path = path;
        util::string::strings path_parts;
        util::string::split(path_parts, args[1], '/');
        if (path_parts.size() == 0) {
            new_path = "/";
        } else {
            for (auto& pp : path_parts) {
                if (pp == ".") {
                    /* nothing to do */
                } else if (pp == "..") {
                    if (new_path == "/") {
                        throw std::runtime_error("path not found: ..");
                    }
                    new_path = util::path::dirname(new_path);
                    if (new_path.empty()) {
                        new_path = "/";
                    }
                } else {
                    completion_entries entries;
                    list_commands(new_path, entries);
                    bool found = false;
                    for (auto& entry : entries) {
                        if (entry.isdir()) {
                            if (entry.name == pp) {
                                const char* sep = "/";
                                if (new_path == "/") {
                                    sep = "";
                                }
                                new_path = new_path + sep + pp;
                                found = true;
                                break;
                            }
                        }
                    }
                    if (!found) {
                        throw std::runtime_error(
                            std::string("path not found: ") + pp);
                    }
                }
            }
        }
        path = new_path;
    } else {
        throw std::runtime_error("too many arguments");
    }
    return true;
}

void shell_session::builtin_cd_completion(completion& completions) {
    builtin_path_completion(completions, "cd",
            {completion_entry::node::command, "cd", "Shell",
             "change directory - cd [path]", "cd"});
}

void shell_session::command_completions(completion& completions) {
    if (completions.argc() != 0) {
        /*
         * Search absolute path for command
         */
        auto the_cmd = find_command(completions.argv(0));
        if (the_cmd != no_command()) {
            command cmd(*the_cmd);
            xia::command::context context(context_.opts, cmd);
            cmd.def.completion(context, completions);
            return;
        }

        /*
         * Search current path for command
         */
        paths dir;
        dir.push_back(path);
        the_cmd = find_command(completions.argv(0), dir);
        if (the_cmd != no_command()) {
            command cmd(*the_cmd);
            xia::command::context context(context_.opts, cmd);
            cmd.def.completion(context, completions);
            return;
        }

        /*
         * Search search path for command
         */
        for (auto& search_path : context_.opts.path) {
            the_cmd = find_command(search_path + "/" + completions.argv(0));
            if (the_cmd != no_command()) {
                command cmd(*the_cmd);
                xia::command::context context(context_.opts, cmd);
                cmd.def.completion(context, completions);
            }
        }
    }
}

static void shell_completion(
    void* user, char const* buf, crossline_completions_t* completion_) {
    shell_session* ssession = static_cast<shell_session*>(user);
    try {
        completion completions(buf);
        ssession->get_completions(completions);
        for (auto& entry : completions.entries) {
            crossline_color_e colour = CROSSLINE_FGCOLOR_WHITE;
            std::string name = entry.name;
            if (entry.isdir()) {
                colour = CROSSLINE_FGCOLOR_WHITE;
            } else if (entry.group == "Shell") {
                colour = CROSSLINE_FGCOLOR_YELLOW;
            } else if (entry.group == "Crate") {
                colour = CROSSLINE_FGCOLOR_MAGENTA;
            } else if (entry.group == "Module") {
                colour = CROSSLINE_FGCOLOR_GREEN;
            } else if (entry.group == "Utilities") {
                colour = CROSSLINE_FGCOLOR_BLUE;
            } else if (entry.group == "QA") {
                colour = CROSSLINE_FGCOLOR_CYAN;
            }
            colour = crossline_color_e(CROSSLINE_FGCOLOR_BRIGHT | colour);
            if (entry.isdir()) {
                ::crossline_completion_add_incomplete_color(
                    completion_, name.c_str(), colour, entry.help.c_str(), colour, '/');
            } else {
                ::crossline_completion_add_color(
                    completion_, name.c_str(), colour, entry.help.c_str(), colour);
            }
        }
    } catch (...) {};
}

void shell(context& context_) {
    if (context_.opts.command_depth > 1) {
        throw std::runtime_error("shell: already running");
    }
    shell_session ssession(context_);
    auto& out = context_.opts.out;
    ::crossline_user_completion_register(
        shell_completion, static_cast<void*>(&ssession));
#ifndef __rtems__
    crossline_history_load(".omni_history");
    out << "XIA Omnitool Shell - XDAQS v" << XDAQS_VERSION << std::endl
        << "  (enter 'builtins' for shell help, tab to complete)" << std::endl;
#else
    out << "XIA Shell (enter 'builtins' for shell help, tab to complete)"
        << std::endl;
#endif
    while (ssession.running) {
        ssession.make_prompt();
        auto line = ::crossline_readline(
            ssession.prompt.c_str(), &ssession.buffer[0], ssession.buffer_size);
        if (line == nullptr) {
            break;
        }
        ssession.execute();
    };
#ifndef __rtems__
    crossline_history_save(".omni_history");
#endif
    ::crossline_user_completion_register(nullptr, nullptr);
}

void shell_comp(context& , completion& ) {
}

void wait(xia::command::context& context) {
    auto period_opt = context.cmd.get_arg();
    size_t multipler = 1;
    switch (period_opt.back()) {
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
      break;
    case 's':
      multipler = 1000;
      break;
    case 'm':
      multipler = 60 * 1000;
      break;
    default:
      throw std::runtime_error("wait: invalid time units: " + period_opt);
      break;
    }
    auto msecs = util::io::get_value<size_t>(period_opt);
    msecs *= multipler;
    if (context.opts.verbose) {
        context.opts.out << "waiting " << msecs << " msecs" << std::endl;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(msecs));
}

void wait_comp(context& context, completion& completions) {
    if (completions.argc() == 2 && completions.incomplete &&
        (completions.argv(1).back() != 's' && completions.argv(1).back() != 'm')) {

        completions.add({completion_entry::node::argument, "s", context.cmd.def.name,
                         "", "s"});
        completions.add({completion_entry::node::argument, "m", context.cmd.def.name,
                         "", "m"});
    }
}

static void command_registration(const definition& cmd) {
    auto fi = std::find(cmd_data->groups.begin(), cmd_data->groups.end(), cmd.group);
    if (fi == cmd_data->groups.end()) {
        cmd_data->groups.push_back(cmd.group);
    }
    cmd_data->cmds.push_back(cmd);
    std::sort(cmd_data->groups.begin(), cmd_data->groups.end());
    std::sort(
        cmd_data->cmds.begin(), cmd_data->cmds.end(), [](auto& a, auto& b) {
        return a.name < b.name;
    });
}

registar::registar(const definition& def) {
    /*
     * Maintain 1 + registar instances of the shared pointer. This
     * ensures the data is valid unitl this object file or the last
     * referenced object file is destructed.
     */
    if (!cmd_data) {
        cmd_data = std::make_shared<command_data>();
    }
    data = cmd_data;
    command_registration(def);
}

static void update_command_enabled(const char* config, const bool state) {
    if (sysconfig::has(config)) {
        const auto& values = sysconfig::gets(config);
        for (const auto& val: values) {
            const auto& name = val.get<std::string>();
            for (auto& cmd : cmd_data->cmds) {
                if (cmd.name == name) {
                    cmd.enabled = state;
                    break;
                }
            }
        }
    }
}

static void update_command_state() {
    update_command_enabled("commands.enabled", true);
    update_command_enabled("commands.disabled", false);
}

static void status(xia::command::context& context) {
    constexpr const char* platform_name = "platform.name";
    if (sysconfig::has(platform_name)) {
        context.opts.status = sysconfig::get(platform_name).get<std::string>();
    } else {
        context.opts.status = "sps.command";
    }
}

static void initialize(xia::command::context& ) {
    return;
}

static void probe(xia::command::context& ) {
    return;
}

static void help_output(std::ostream& out) {
    out << "Options: " << std::endl;
    out << "    -o[out_file_flag]         Output file. Default is the console."
        << std::endl;
    out << "    -c[cmd_file_flag...]      File of commands to execute."
        << std::endl;
    out << "    -q                        Quiet output"
        << std::endl;
    auto ci = xia::command::find_command("/util/help");
    if (xia::command::valid_command(ci)) {
        const xia::command::definition& cmd = *ci;
        out << "  COMMANDS:" << std::endl
            << "      " << cmd.name << " - " << cmd.help << std::endl
            << "        eg '-- help -l'" << std::endl
            << std::endl;
    } else {
        out << "  No help found; please report to XIA" << std::endl;
    }
}

static int do_run_command(std::ostream& sout, int argc, char* argv[]) {
    char* cmd_file = nullptr;
    char* out_file = nullptr;
    bool quiet = false;
    int cmd_start = 1;

    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] == '-') {
            switch (argv[i][1]) {
                case ('-'):
                    cmd_start = i + 1;
                    i = argc;
                    break;
                case ('c'):
                    cmd_file = &argv[i][2];
                    i++;
                    cmd_start = i + 1;
                    break;
                case ('o'):
                    out_file = &argv[i][2];
                    i++;
                    cmd_start = i + 1;
                    break;
                case ('q'):
                    quiet = true;
                    i++;
                    cmd_start = i + 1;
                    break;
                case ('h'):
                default:
                    help_output(sout);
                    return 0;
            }
        }
    }

    std::ostream* out = &sout;
    std::ofstream output;
    if (out_file != nullptr) {
        std::string outfile = out_file;
        output.open(outfile);
        if (!output) {
            throw std::runtime_error("cannot open: " + outfile);
        }
        out = &output;
    }

    xia::command::session_options session_opts(*out);
    if (sysconfig::exists("system.omnitool.root")) {
        session_opts.root =
            sysconfig::get("system.omnitool.root").get<std::string>();
    } else {
        if (mib::contains("system.omnitool.root")) {
            session_opts.root =
                mib::find("system.omnitool.root").get<std::string>();
        }
    }
    session_opts.verbose = quiet;
    xia::command::arguments cmds;
    for (int i = cmd_start; i < argc; ++i) {
        cmds.push_back(argv[i]);
    }
    if (cmd_file != nullptr) {
        std::string name(cmd_file);
        xia::command::load_commands(name, cmds);
    }

    /*
     * Default path is /util and users can prepend a path, for example:
     *   /crate:/module
     */
    session_opts.path = {"/sys", "/util"};

    session_opts.ops.set("status", [](xia::command::context& context) {
        status(context);
    }, false);
    session_opts.ops.set("init", [](xia::command::context& context) {
        initialize(context);
    }, true);
    session_opts.ops.set("probe", [](xia::command::context& context) {
        probe(context);
    }, true);

    /*
     * Update the commands with the current system configuration.
     */
    update_command_state();

    /*
     * By default run the shell if the user passes no options.
     */
    if (cmds.empty()) {
        cmds.push_back("shell");
    }

    /*
     * Execute the commands as a batch.
     */
    xia::command::batch batch;
    batch.parse(cmds, session_opts.path);
    batch.execute(session_opts);

    return EXIT_SUCCESS;
}

int run_command(int argc, char* argv[]) {
#ifdef __rtems__
    auto stdout_fileno = fileno(stdout);
    auto dup_stdout = dup(stdout_fileno);
    if (dup_stdout < 0) {
        std::cout << "err: stdout dup error: " << stdout_fileno << " - "
                  << strerror_clean(errno)
                  << std::endl;
        return -1;
    }
    __gnu_cxx::stdio_filebuf<char> redirect(dup_stdout, std::ios::out);
    std::ostream stdout_ostream(&redirect);
    std::ostream* out = &stdout_ostream;
#else
    std::ostream* out = &std::cout;
#endif
    try {
        return do_run_command(*out, argc, argv);
    } catch (const std::exception& e) {
        *out << "err: command: " << e.what() << std::endl;
    }
#ifdef __rtems__
    close(dup_stdout);
#endif
    return -1;
}
}
}
