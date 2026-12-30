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

from . import comms
from . import mib
from . import ping


class controller:

    def __init__(self, ip, port, reconnect=False):
        self.conn = comms.connection(ip, port, reconnect)
        self.mib = mib.mib(self)
        self.ping = ping.pinger(self)
        key = 'acq.ctrl.map'
        mibs = self.mib.get(key)
        if mibs is None:
            raise RuntimeError('cannot get acq.ctrl.map')
        if key not in mibs:
            raise RuntimeError('acq.ctrl.map not found')
        cmaps = mibs[key].split(',')
        if len(cmaps) != 1:
            raise RuntimeError('invalid acq.ctrl.map')
        cmap = cmaps[0].split('.')
        if len(cmap) != 3:
            raise RuntimeError('invalid acq.ctrl.map: {}'.format(cmaps[0]))
        self.group = cmap[0]
        self.number = cmap[1]
        self.device_id = cmap[2]
        self.id = '{}.{}.{}'.format(self.group, self.number, self.device_id)
