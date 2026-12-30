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

import json

from . import commands


class task:

    def __init__(self,
                 ctrl,
                 task_type,
                 task_label,
                 has_channels=True,
                 period=0.5):
        self.ctrl = ctrl
        self.task_type = task_type
        self.task_label = task_label
        self.has_channels = has_channels
        self.periodic = False
        self.period = period
        self.mode = ''
        self.active = False
        self.channels = None
        self.cmd = commands.command(ctrl, 'run')

    def fetch(self):
        req = {'task_type': self.task_type, 'task_mode': 'get'}
        self.cmd.request(req)
        resp = self.cmd.response()
        self.mode = resp['task_mode']
        if self.mode != 'off':
            self.process_run(resp)
            self.active = True
        else:
            self.active = False

    def start(self):
        if self.channels is None:
            raise RuntimeError('runtask: start has no channels')
        period = self.period
        args = {}
        if self.periodic:
            self.mode = 'duration'
            args = {'duration': 0, 'period': period}
        else:
            self.mode = 'count'
            args = {'count': 1, 'period': period}
        if self.has_channels:
            args['channels'] = self.channels
        task = {'task_type': self.task_type, 'task_mode': self.mode} | args
        self.active = True
        if self.mode == 'count':
            self.single_count = len(self.channels)
        self.cmd.request(task)
        resp = self.cmd.response()
        if resp != 'success':
            raise RuntimeError('runtask: {}: {}'.format(
                resp, self.cmd.last_status()))

    def stop(self):
        if self.active:
            req = {'task_type': self.task_type, 'task_mode': 'off'}
            self.active = False
            self.mode = 'off'
            self.cmd.request(req)

    def process_run(self, run):
        for key in run:
            if key == 'task_mode':
                self.mode = run['task_mode']
            elif key == 'count':
                self.count = run['count']
            elif key == 'duration':
                self.duration = run['duration']
            elif key == 'period':
                self.period = run['period']
            elif key == 'channels':
                self.channels = run['channels']
            elif key in ['event', 'task_type']:
                pass
            else:
                raise RuntimeError('runtask: invalid key in resp: ' + key)
            if self.mode == 'duration':
                self.periodic = True
            else:
                self.periodic = False
