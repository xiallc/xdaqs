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

#include <pixie/commands.hpp>

namespace xia {
namespace omnitool {
namespace command {

command_handler_decl(script);
static const xia::command::definition script_cmd = {
    false,
    "Utilities", "/util/script",
    command_handers(script),
    {"init"},
    1, 1, 0,
    {},
    "file",
    "run an omni script. Limit 2 recursive calls (including shell)"
};

static xia::command::registar script_register(script_cmd);

void register_commands() {
}
}
}
}
