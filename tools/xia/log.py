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

import queue
import threading
import time


def log_level(level):
    if level == 0:
        return 'OFF'
    elif level == 1:
        return 'ERROR'
    elif level == 2:
        return 'WARNING'
    elif level == 3:
        return 'INFO'
    elif level == 4:
        return 'DEBUG'
    return 'UNKNOWN'


def get(announce, timeout=None):
    while True:
        ann = announce.wait_for(timeout)
        if ann is None:
            return None
        typ = ann['announce']['type']
        if typ == 'log':
            log = ann['log']
            return log


def string(log):
    return '{:6d} {:7} {:2} {}'.format(log['counter'], log_level(log['level']),
                                       log['datetime'], log['entry'])


class watcher:

    def __init__(self):
        self.entries = queue.Queue()
        self.running = False
        self.workers = None

    class _watch_worker:

        def __init__(self, entries, announce):
            self.running = True
            self.entries = entries
            self.announce = announce
            self.thread = threading.Thread(target=self._worker,
                                           daemon=True).start()

        def _worker(self):
            while self.running:
                try:
                    log = get(self.announce, 0.200)
                    if log is not None:
                        self.entries.put((self.announce.ctrl.id,
                                          self.announce.ctrl.conn.ip, log))
                except KeyboardInterrupt as e:
                    self.running = False

    def start(self, announcers):
        if self.running or self.workers is not None:
            raise RuntimeError('watcher already running')
        self.running = True
        self.workers = []
        for announce in announcers:
            self.workers += [self._watch_worker(self.entries, announce)]

    def stop(self):
        self.running = False
        for w in self.workers:
            w.running = False
        while True:
            self.workers = [
                w for w in self.workers
                if w.thread is not None and w.thread.is_alive()
            ]
            if len(self.workers) == 0:
                break
            time.sleep(0.250)

    def get(self, timeout=None):
        id, ip, entry = self.entries.get()
        return id, ip, entry
