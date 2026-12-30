/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2026 XIA LLC, All rights reserved.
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

#include <omnitool-sys.hpp>

namespace xia {
namespace omnitool {
namespace sys {

command_handler_decl(connect);
static const command::definition connect_cmd = {
    false,
    "System", "/sys/connect",
    command_handers(connect),
    { },
    0, 2, 0,
    { command_opt_decl("L") },
    "[-L base port] [ip addr]",
    "Connect to a controller, optionally with -L list mode port"
};

static command::registar connect_register(connect_cmd);

command_handler_decl(disconnect);
static const command::definition disconnect_cmd = {
    false,
    "System", "/sys/disconnect",
    command_handers(disconnect),
    { },
    0, 2, 0,
    { },
    "[id]",
    "Disconnect a controller"
};

static command::registar disconnect_register(disconnect_cmd);

command_handler_decl(boot);
static const command::definition boot_cmd = {
    false,
    "System", "/sys/boot",
    command_handers(boot),
    { },
    0, 2, 0,
    { },
    "[id]",
    "Boot a controller"
};

static command::registar boot_register(boot_cmd);

command_handler_decl(show);
static const command::definition show_cmd = {
    false,
    "System", "/sys/show",
    command_handers(show),
    { },
    0, 3, 0,
    { command_opt_decl("S") },
    "[id]",
    "Show connected controllers and stats"
};

static command::registar show_register(show_cmd);

void register_commands() {
}
}
}
}
