#! /usr/bin/env python3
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

import argparse
import datetime
import json
import sys

from . import announcements
from . import controllers
from . import log
from . import ping
from . import trace


def humanise_time(usecs):
    if usecs < 1000:
        return '{0:4d} usec'.format(int(usecs))
    if usecs < 1000000:
        return '{0:4d} msec'.format(int(usecs / 1000))
    return '{0:4.3} sec'.format(usecs / 1000000)


def connect(ips, port, reconnect=False):
    ctrls = []
    for ip in ips:
        ctrls += [controllers.controller(ip, port, reconnect)]
    return ctrls


def default_args(opts):
    return opts.controllers.split(','), opts.port


def ping_cmd(opts):
    ips, port = default_args(opts)
    ctrls = connect(ips, port)
    count = 0
    print('ping count:', opts.count)
    while count < opts.count:
        count += 1
        for ctrl in ctrls:
            ctrl.ping.ping()
    for ctrl in ctrls:
        print(ctrl.conn.ip, '|', humanise_time(ctrl.ping.rtt), 'avg:',
              humanise_time(ctrl.ping.rtt_avg), 'min:',
              humanise_time(ctrl.ping.rtt_min), 'max:',
              humanise_time(ctrl.ping.rtt_max))


def log_cmd(opts):
    ips, port = default_args(opts)
    announcers = [
        announcements.announcer(ctrl) for ctrl in connect(ips, port, True)
    ]
    logger = log.watcher()
    logger.start(announcers)
    now = datetime.datetime.now()
    lstr = 'Logging started at {0}'.format(now)
    print(lstr)
    if opts.file is not None:
        if opts.json:
            lstr = json.dumps({'start': str(now)})
        print(lstr, file=opts.file)
    try:
        while True:
            id, ip, entry = logger.get()
            lstr = '{0:8} {1:10} {2}'.format(id, ip, log.string(entry))
            print(lstr)
            if opts.file is not None:
                if opts.json:
                    lstr = json.dumps({
                        'ip': ip,
                        'controller': id,
                        'log': entry
                    })
                print(lstr, file=opts.file)
    except KeyboardInterrupt as e:
        pass
    print('stopping ... ', end='')
    logger.stop()
    print('done')


def trace_cmd(opts):
    ips, port = default_args(opts)
    if len(ips) != 1:
        raise RuntimeError('trace: only one controller')
    ctrls = connect(ips, port)
    tracer = trace.tracer(ctrls[0])
    monitor = opts.monitor
    if monitor:
        print('trace: {0:5} '.format(0), end='')
    else:
        channels = [int(c) for c in opts.channels.split(',')]
        period = opts.period
        count = opts.count
        periodic = opts.count != 0
        if count <= len(channels):
            periodic = False
        if count < len(channels):
            count = len(channels)
        tracer.fetch()
        if tracer.run.active:
            raise RuntimeError('trace: alread active')
        tracer.start(channels, periodic, period)
        print('trace: {0:5} of {1} '.format(0, count), end='')
    sys.stdout.flush()
    cnt = 0
    while True:
        try:
            if tracer.wait_for() is None:
                continue
        except KeyboardInterrupt:
            break
        while True:
            adc_trace = tracer.pop_json()
            if adc_trace is None:
                break
            print(json.dumps(adc_trace), file=opts.file)
            cnt += 1
        print('\rtrace: {0:5} '.format(cnt), end='')
        if not monitor:
            print('of {}'.format(count), end='')
            if cnt >= count:
                break
        sys.stdout.flush()
    print()
    print('stopping ... ', end='')
    tracer.stop()
    print('done')


def run(args, prog):

    description = 'Run ACQ command'
    argsp = argparse.ArgumentParser(prog=prog, description=description)
    argsp.add_argument('-p',
                       '--port',
                       type=int,
                       help='controller TCP port: %(default)r',
                       default=5760)
    argsp.add_argument('-C',
                       '--controllers',
                       help='controller IP address list',
                       required=True)
    cmdsp = argsp.add_subparsers(
        help='use -h/--help after the command to see help')

    pingp = cmdsp.add_parser('ping', help='ping the controllers')
    pingp.add_argument('-C',
                       '--count',
                       help='number of pings: %(default)r',
                       type=int,
                       default=100)
    pingp.set_defaults(func=ping_cmd)

    logp = cmdsp.add_parser('log',
                            help='collect the logs from the controllers')
    logp.add_argument('-f',
                      '--file',
                      help='write the log to a file',
                      type=argparse.FileType('a', encoding='utf-8'))
    logp.add_argument('-j',
                      '--json',
                      help='write the log to a file as JSON: %(default)r',
                      action='store_true',
                      default=False)
    logp.set_defaults(func=log_cmd)

    tracep = cmdsp.add_parser('trace',
                              help='collect ADC traces from a controller')
    tracep.add_argument('-c',
                        '--channels',
                        help='channels list: %(default)r',
                        default=None)
    tracep.add_argument('-p',
                        '--period',
                        help='period: %(default)r',
                        type=float,
                        default=0.200)
    tracep.add_argument('-C',
                        '--count',
                        help='count at period: %(default)r',
                        type=int,
                        default=0)
    tracep.add_argument('-m',
                        '--monitor',
                        help='monitor collecting traces: %(default)r',
                        action='store_true',
                        default=False)
    tracep.add_argument('-f',
                        '--file',
                        help='write the traces to a file',
                        type=argparse.FileType('w', encoding='utf-8'))
    tracep.set_defaults(func=trace_cmd)

    opts = argsp.parse_args(args)

    ec = 0
    try:
        opts.func(opts)
    except Exception as e:
        print('error: {}'.format(str(e)))
        ec = 1
    sys.exit(ec)
