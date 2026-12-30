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


class pinger:

    def __init__(self, ctrl):
        self.cmd = commands.command(ctrl, 'ping')
        self.count = 0
        self.rtt_min = sys.maxsize
        self.rtt_max = 0
        self.rtt_total = 0
        self.rtt_avg = 0

    def ping(self):
        self.count += 1
        self.cmd.request({'id': self.count, 'timestamp': commands.timestamp()})
        data = self.cmd.response()
        ts = commands.timestamp()
        sent_at = data['timestamp']
        self.rtt = int(ts - sent_at)
        if self.rtt < self.rtt_min:
            self.rtt_min = self.rtt
        if self.rtt > self.rtt_max:
            self.rtt_max = self.rtt
        self.rtt_total += self.rtt
        self.rtt_avg = self.rtt_total / self.count
