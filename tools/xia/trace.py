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

import base64
import json
import struct

from . import runtask


class tracer:

    def __init__(self, ctrl):
        self.ctrl = ctrl
        self.run = runtask.task(ctrl, 'adc_traces', 'ARC Trace')
        self.traces = []

    def wait_for(self, timeout=None):
        while True:
            msg = self.ctrl.conn.receive(timeout)
            if msg is None:
                return None
            if msg['port'] == 8:
                self.traces += [msg['data']]
                return len(self.traces)

    def start(self, channels, periodic, period):
        self.traces = []
        self.run.channels = channels
        self.run.periodic = periodic
        self.run.period = period
        self.run.start()

    def stop(self):
        self.run.stop()

    def fetch(self):
        self.run.fetch()

    def pop_json(self):
        if len(self.traces) == 0:
            return None
        tbin = self.traces.pop(0)
        status_word, min_val, max_val = struct.unpack('!LHH', tbin[0:8])
        channel = status_word & 0xff
        header_size = status_word >> 24
        trace = {
            'controller': self.ctrl.id,
            'number': self.ctrl.number,
            'device_id': self.ctrl.device_id,
            'channel': channel,
            'header_size': header_size,
            'min_val': min_val,
            'max_val': max_val,
            'data': base64.b64encode(tbin[header_size:]).decode('utf-8')
        }
        return trace
