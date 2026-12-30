/*
 * Copyright (C) 2025 Contemporary Software Pty Ltd
 * All rights reserved.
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

#ifndef CS_PTY_HPP
#define CS_PTY_HPP

#include <cstdio>
#include <functional>
#include <string>

#include <cs/sync.hpp>

#include <rtems/termiosdevice.h>
#include <rtems/termiostypes.h>

namespace cs {
namespace pty {
using termios_ptr = struct termios*;
using consttermios_ptr = const struct termios*;
using termios_tty = rtems_termios_tty;
using termios_tty_ptr = termios_tty*;
using termios_dev_context = rtems_termios_device_context;
using termios_dev_context_ptr = termios_dev_context*;

/*
 * Set of STD IO files.
 *
 * Set stdin, stdout and stderr to them to redirect standard IO.
 */
struct stdio {
    using file_ptr = FILE*;
    file_ptr in;
    file_ptr out;
    file_ptr err;
    stdio();
    stdio(const stdio& orig);
    bool is_open() const;
    bool open(const std::string& dev);
    void close();
    void reset();
    stdio& operator=(const stdio& from);
};

/*
 * A pty device.
 *
 * This object must continue to exist and not moved once created. The
 * context field is registered in the termios device node.
 */
struct device {
    using lock_type = sync::variable::lock_type;
    using lock_guard = std::lock_guard<lock_type>;
    using buffer_type = std::vector<char>;
    using write = std::function<ssize_t(const void*,size_t)>;

    /* Must be first and hackish but this is the RTEMS termios API */
    termios_dev_context context;
    termios_tty_ptr tty;

    lock_type lock;
    bool dev_open;
    std::string path;

    write writer;

    sync::variable termios_waiter;
    sync::variable pty_waiter;

    buffer_type buffer;
    size_t level;

    device();
    ~device();

    /*
     * Create the pty. Called once and once created it cannot be
     * destory or uninstalled.
     */
    void create(const std::string& path, const size_t buffer_size);

    /*
     * Open this pty
     */
    bool open(stdio& io);
    void close(stdio& io);

    /*
     * Status
     */
    bool is_installed();
    bool is_open();

    /*
     * Data into and out or the pty.
     */
    void pty_read_input(const void* data, size_t len);
    int pty_read();
};

}  // namespace pty
}  // namespace cs

#endif /* CS_PTY_HPP */
