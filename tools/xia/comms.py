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

import copy
import os
import socket
import time
import zlib


def hex_dump(data):
    hex_str = ' '.join(f'{byte:02x}' for byte in data)
    ascii_str = ''
    for byte in data:
        if 32 <= byte < 127:
            ascii_str += chr(byte)
        else:
            ascii_str += '.'
    n = 16
    hex_str_lines = [
        hex_str[i:i + n * 3] for i in range(0, len(hex_str), n * 3)
    ]
    asscii_str_lines = [
        ascii_str[i:i + n] for i in range(0, len(ascii_str), n)
    ]
    return os.linesep.join(
        [i[0] + ' ' + i[1] for i in zip(hex_str_lines, asscii_str_lines)])


class framer:

    def __init__(self):
        self.size = 0
        self.fifo = bytearray(8)
        self.crc = 0
        self.payload_size = None
        self.port = 0
        self.buffer_size = 512 * 1024
        self.buffer = bytearray()
        self.rx_count = 0
        self.frames = []
        self.trace = False
        self.count = 0

    def input(self, byte):
        self.fifo = self.fifo[1:] + bytearray([byte & 0xff])
        self.count += 1
        if self.trace:
            print('RX data:')
            print(hex_dump(self.fifo))

    def valid(self):
        self.calc_crc()
        word = self.fifo[4] | (self.fifo[5] << 8) | \
            (self.fifo[6] << 16) | (self.fifo[7] << 24)
        return self.crc == word

    def calc_crc(self):
        self.crc = zlib.crc32(self.fifo[:4], 0)

    def reset(self):
        self.fifo = bytearray(8)

    def and_word(self, value):
        for b in range(3, 0, -1):
            self.fifo[b] &= value & 0xff
            value >>= 8

    def or_word(self, value):
        for b in range(3, 0, -1):
            self.fifo[b] |= value & 0xff
            value >>= 8

    def get_word(self, index):
        value = 0
        b = index * 4
        e = b + 4
        while b < e:
            value <<= 8
            value |= self.fifo[b]
            b += 1
        return value >> 0

    def set_word(self, index, value):
        b = ((index + 1) * 4) - 1
        e = b - 3
        while b >= e:
            self.fifo[b] = value & 0xff
            value >>= 8
            b -= 1

    def set_payload(self, payload):
        self.and_word(~0x3ffff)
        self.or_word(payload & 0x3ffff)

    def get_payload(self):
        return self.get_word(0) & 0x3ffff

    def set_port(self, port):
        self.and_word(~(0xff << 18))
        self.or_word((port & 0xff) << 18)

    def get_port(self):
        return (self.get_word(0) >> 18) & 0xff

    def set_hdr(self, port, payload):
        self.set_payload(payload)
        self.set_port(port)
        self.calc_crc()
        self.set_word(1, self.crc)

    def swap32(self, data, index):
        for i in range(0, 2):
            t = data[index + i]
            data[index + i] = data[index + (3 - i)]
            data[index + (3 - i)] = t

    def receive(self, data):
        if self.trace:
            print('framer: rx: in =', len(data), 'buffer_level =',
                  len(self.buffer))
        while len(data) > 0:
            if self.payload_size == None:
                b = data[0]
                data = data[1:]
                self.input(b)
                self.calc_crc()
                if self.crc == self.get_word(1):
                    payload = self.get_payload()
                    if self.trace:
                        print('framer: rx: payload =', hex(payload),
                              'buffer_level =', len(self.buffer),
                              'data.length =', len(data))
                    if payload > self.buffer_size:
                        print("sps: framer: payload too large")
                        continue
                    if payload == 0:
                        print("sps: framer: payload size is 0!")
                        continue
                    self.payload_size = payload
                    self.port = self.get_port()
                    self.buffer = bytearray()
                    amount = len(data)
                    if self.trace:
                        print('framer: rx: amount =', amount)
                    if payload < amount:
                        if self.trace:
                            print('framer: rx: some left', amount, payload)
                        self.update_buffer(data[:payload])
                        data = data[payload:]
                    else:
                        # payload is all or more of the remaining data
                        if self.trace:
                            print('framer: rx: all or more', amount, payload)
                        self.update_buffer(data)
                        data = bytearray()
            else:
                remaining = self.payload_size - len(self.buffer)
                if self.trace:
                    print('framer: rx: remaining =', remaining,
                          'data.length =', len(data), 'payload_size =',
                          self.payload_size)
                if len(data) <= remaining:
                    self.update_buffer(data)
                    if self.trace:
                        print('framer: rx: all data used')
                    break
                if self.trace:
                    print('framer: rx: use remaining')
                self.update_buffer(data[:remaining])
                data = data[remaining:]
        if self.trace:
            print('framer: rx: out')

    def update_buffer(self, data):
        self.buffer += data
        if self.trace:
            print('framer: rx: update_buffer: buffer_level =',
                  len(self.buffer))
        if self.payload_size and len(self.buffer) >= self.payload_size:
            port = self.port
            self.payload_size = None
            self.port = 0
            buffer = copy.copy(self.buffer)
            self.buffer = bytearray()
            self.frames += [{'port': port, 'data': buffer}]

    def data(self):
        return self.fifo

    def get_frame(self):
        frame = self.frames[0]
        self.frames = self.frames[1:]
        return frame

    def has_frame(self):
        return len(self.frames) != 0


class connection:

    def __init__(self, ip, port, reconnect=False):
        self.ip = ip
        self.port = port
        self.sock = socket.create_connection((self.ip, self.port))
        self.rx = framer()
        self.tx = framer()
        self.reconnect = reconnect
        self.trace = False

    def receive(self, timeout=None):
        self.sock.settimeout(timeout)
        while not self.rx.has_frame():
            try:
                data = self.sock.recv(128 * 1024)
            except ConnectionResetError:
                self.reconnect = True
            except KeyboardInterrupt:
                raise
            except socket.timeout:
                return None
            except:
                data = ''
            if len(data) == 0:
                if self.reconnect:
                    self.sock.close()
                    print('disconnected')
                    connected = False
                    while not connected:
                        print('reconnecting')
                        time.sleep(5)
                        try:
                            self.sock = socket.create_connection(
                                (self.ip, self.port))
                            connected = True
                        except ConnectionRefusedError as e:
                            pass
                        except:
                            raise
                    self.rx = framer()
                    print('reconnected')
                else:
                    return None
            else:
                if self.trace:
                    print('receiver:', len(data))
                    print(hex_dump(data))
                self.rx.receive(data)
        return self.rx.get_frame()

    def send(self, port, data):
        self.tx.reset()
        self.tx.set_hdr(port, len(data))
        buffer = self.tx.data() + bytearray(data, 'utf-8')
        self.sock.send(buffer)
