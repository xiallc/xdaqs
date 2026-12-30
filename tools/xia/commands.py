#! /usr/bin/env python3

import copy
import json
import os
import socket
import sys
import time
import zlib

tid = 0


def next_tid():
    tid += 1
    return tid


def timestamp():
    return time.time() * 1000000


class command:

    def __init__(self, ctrl, cmd):
        self.ctrl = ctrl
        self.cmd = cmd
        self.req = {
            'request': {
                'version': 0,
                'tid': tid + 1,
                'cmd': cmd,
                'timestamp': timestamp()
            },
            cmd: None
        }
        self.resp = None

    def make_req(self, data):
        self.req['request']['timestamp'] = timestamp()
        self.req[self.cmd] = data
        return json.dumps(self.req)

    def process_resp(self, data):
        self.resp = json.loads(data.decode('utf-8'))

    def cmd_is(self):
        if self.resp:
            return self.resp['response']['cmd']
        return ''

    def request(self, data):
        self.ctrl.conn.send(0, self.make_req(data))

    def response(self):
        while True:
            resp = self.ctrl.conn.receive()
            if resp['port'] == 0:
                self.process_resp(resp['data'])
                if self.resp['response']['cmd'] == self.cmd:
                    if self.cmd not in self.resp:
                        return self.resp['response']['status']
                    else:
                        return self.resp[self.cmd]

    def last_status(self):
        if self.resp is not None and 'response' in self.resp:
            if 'status' in self.resp['response'] and 'what' in self.resp[
                    'response']:
                return '{}: {}'.format(self.resp['response']['status'],
                                       self.resp['response']['what'])
        return None
