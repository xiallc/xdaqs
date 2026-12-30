# SPDX-License-Identifier: Apache-2.0

#
# Copyright 2026 XIA LLC, All rights reserved.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

import sys

from . import commands


class mib:

    def __init__(self, conn):
        self.cmd = commands.command(conn, 'mib')

    @staticmethod
    def _make_mib(mibs, resp, parent_path=''):
        for key in resp:
            path = parent_path + key
            if isinstance(resp[key], dict):
                mib._make_mib(mibs, resp[key], path + '.')
            else:
                mibs[path] = resp[key]

    def get(self, mibs):
        if type(mibs) is str:
            mibs = [mibs]
        req = {'query_type': 'get', 'query': mibs}
        self.cmd.request(req)
        resp = self.cmd.response()
        mibs = {}
        mib._make_mib(mibs, resp)
        return mibs
