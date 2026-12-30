/*
 * Copyright (C) 2026 Contemporary Software Pty Ltd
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

#include <stdio.h>

#include <cstring>
#include <mutex>
#include <string>

namespace cs {
namespace error {
using lock_type = std::mutex;
using lock_guard = std::lock_guard<lock_type>;

/*
 * Use a lock to protect the strerror call. No need to guess the
 * string size.
 */
static lock_type strerror_lock;

#if defined(_MSC_VER)
/* VC cannot see strerror is protected. Disable the warning */
#pragma warning(push)
#pragma warning(disable : 4996)
#endif /* _MSC_VER */

std::string error_str(int err) {
    lock_guard guard(strerror_lock);
    std::string errstr(std::strerror(err));
    return errstr;
}

#if defined(_MSC_VER)
#pragma warning(pop)
#endif /* _MSC_VER */

}  // namespace error
}  // namespace cs
