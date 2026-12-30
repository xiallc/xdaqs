/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * Copyright (C) 2020 Chris Johns <chris@contemporary.software>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#if !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include <system_error>

#include <rtems/error.hpp>
#include <rtems/thread.hpp>

namespace rtems {
namespace thread {
#if RTEMS_THREAD_WINDOWS

#define MINIMUM_STACK_SIZE (64 * 1024UL)
#define MAXIMUM_POSIX_PRIORITY (255)

static int win32_priority_from_posix(int priority) {
  /*
   * Windows only has 7 possible levels. Approximate the POSIX
   * priority to one of these level.
   */
  int win_priority;
  if (priority <= 0) {
    win_priority = THREAD_PRIORITY_IDLE;
  } else if (priority >= 99) {
    win_priority = THREAD_PRIORITY_TIME_CRITICAL;
  } else {
    static constexpr int levels[] = {
        THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_BELOW_NORMAL,
        THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_ABOVE_NORMAL,
        THREAD_PRIORITY_HIGHEST};
    constexpr int n = static_cast<int>(sizeof(levels) / sizeof(levels[0]));
    int bucket = (priority * n) / MAXIMUM_POSIX_PRIORITY;
    if (bucket >= n) {
      bucket = n - 1;
    }
    win_priority = levels[bucket];
  }
  return win_priority;
}

static void win32_apply_scheduling(HANDLE handle, const attributes& attr) {
  switch (attr.get_scheduler_policy()) {
  case attributes::sched_fifo:
  case attributes::sched_roundrobin:
    ::SetPriorityClass(::GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    ::SetThreadPriorityBoost(handle, TRUE);
    break;
  case attributes::sched_sporadic:
  case attributes::sched_other:
  default:
    ::SetPriorityClass(::GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
    ::SetThreadPriorityBoost(handle, FALSE);
    break;
  }
  ::SetThreadPriority(handle, win32_priority_from_posix(attr.get_priority()));
}

#else /* RTEMS_THREAD_WINDOWS */

/*
 * Support for pthread
 */
#include <pthread.h>

#ifdef __rtems__
#include <rtems.h>
#define MINIMUM_STACK_SIZE RTEMS_MINIMUM_STACK_SIZE
#else /* __rtems__ */
#define MINIMUM_STACK_SIZE (8 * 1024UL)
#endif /* __rtems__ */

#if HAVE_GET_SCHEDULER_NAME
extern "C" bool get_scheduler_name(rtems_id sid, char* name);
#endif

#if HAVE_GET_SCHEDULER_NAME
bool get_scheduler_name(rtems_id sid, char* name) {
  name[0] = 'N';
  name[1] = 'O';
  name[2] = 'P';
  name[3] = '\0';
  return true;
}
#endif

#ifdef __FreeBSD__
#include <pthread_np.h>
static inline int pthread_getattr_np(pthread_t p, pthread_attr_t* a) {
  return pthread_attr_get_np(p, a);
}
#endif /* __FreeBSD__ */

#ifdef SCHED_SPORADIC
#define HAVE_SCHED_SPORADIC 1
#endif /* SCHED_SPORADIC */
static int self_get_posix_prio_from_rtems_prio(const attributes& attr) {
  const auto rprio = attr.get_rtems_priority();
  int pprio = -1;
  if (rprio > 0) {
    /*
     * Use explicit values for the POSIX range here. The POSIX calls
     * sched_get_priority_max() and sched_get_priority_min() return a
     * schedulars range and that may be out of range in a thread
     * create call.
     */
    constexpr int pmin = 255;
    constexpr int pmax = 1;
    constexpr int range = std::max(pmin, pmax) - std::min(pmin, pmax) + 1;
    pprio = rprio / (range / 255);
  }
  return pprio;
}

static int self_set_rtems_priority(const attributes& attr) {
  const auto rprio = attr.get_rtems_priority();
  int pprio = attr.get_priority();
  if (rprio > 0) {
#ifdef __rtems__
    rtems_task_priority old;
    runtime_error_check(rtems_task_set_priority(RTEMS_SELF, rprio, &old));
    pprio = -1;
#else  /* __rtems__ */
    pprio = self_get_posix_prio_from_rtems_prio(attr);
#endif /* __rtems__ */
  }
  return pprio;
}

static void self_set_rtems_scheduler(const attributes& attr) {
#ifdef __rtems__
  const auto& scheduler = attr.get_scheduler();
  if (!scheduler.empty()) {
    char sname[4] = {' ', ' ', ' ', ' '};
    for (size_t c = 0; c < sizeof(sname); ++c) {
      if (c >= scheduler.length()) {
        break;
      }
      sname[c] = scheduler[c];
    }
    rtems_name scheduler_name =
        rtems_build_name(sname[0], sname[1], sname[2], sname[3]);
    rtems_id scheduler_id;
    runtime_error_check(rtems_scheduler_ident(scheduler_name, &scheduler_id),
                        "get scheduler id");
    runtime_error_check(rtems_task_set_scheduler(RTEMS_SELF, scheduler_id, 1),
                        "set scheduler id");
  }
#else  /* __rtems__ */
  (void)attr;
#endif /* __rtems__ */
}

#endif /* RTEMS_THREAD_WINDOWS */

void system_error_check(int ec, const char* what) {
  if (ec != 0) {
    throw std::system_error(ec, std::system_category(), what);
  }
}

attributes::attributes()
    : priority(-1), rtems_priority(-1), stack_size(MINIMUM_STACK_SIZE),
      attr(sched_inherit), policy(sched_fifo) {
  update();
}

attributes::attributes(const attributes& attr)
    : name(attr.name), priority(attr.priority),
      rtems_priority(attr.rtems_priority), stack_size(attr.stack_size),
      scheduler(attr.scheduler), attr(attr.attr), policy(attr.policy) {}

void attributes::set_name(const std::string& name_) {
  set_name(name_.c_str());
}

void attributes::set_name(const char* name_) {
  name = name_;
#ifdef __linux__
  if (name.size() > (16 - 1)) {
    name.resize(16U - 1U);
  }
#endif /* __linux__ */
}

const std::string& attributes::get_name() const {
  return name;
}

void attributes::set_priority(int priority_) {
  priority = priority_;
}

int attributes::get_priority() const {
  return priority;
}

void attributes::set_rtems_priority(int priority_) {
  rtems_priority = priority_;
}

int attributes::get_rtems_priority() const {
  return rtems_priority;
}

void attributes::set_stack_size(size_t size) {
  stack_size = size;
}

size_t attributes::get_stack_size() const {
  return stack_size;
}

void attributes::set_scheduler(const std::string& scheduler_) {
  scheduler = scheduler_;
}

void attributes::set_scheduler(const char* scheduler_) {
  scheduler = scheduler_;
}

const std::string& attributes::get_scheduler() const {
  return scheduler;
}

attributes::sched_attr attributes::get_scheduler_attr() const {
  return attr;
}

void attributes::set_scheduler_policy(sched_policy policy_) {
  attr = sched_explicit;
  policy = policy_;
}

attributes::sched_policy attributes::get_scheduler_policy() const {
  return policy;
}

void attributes::commit() {
#if RTEMS_THREAD_WINDOWS
  HANDLE handle = GetCurrentThread();

  win32_apply_scheduling(handle, *this);

  if (!name.empty()) {
    std::wstring wname(name.begin(), name.end());
    ::SetThreadDescription(handle, wname.c_str());
  }
#else /* RTEMS_THREAD_WINDOWS */
  pthread_t pid = ::pthread_self();

  system_error_check(::pthread_setname_np(pid, name.c_str()), "getting name");

  int spolicy;
  struct sched_param sched_param;

  system_error_check(::pthread_getschedparam(pid, &spolicy, &sched_param),
                     "getting scheduler parameters");

  switch (policy) {
  case sched_other:
    spolicy = SCHED_OTHER;
    break;
  case sched_fifo:
    spolicy = SCHED_FIFO;
    break;
  case sched_roundrobin:
    spolicy = SCHED_RR;
    break;
  case sched_sporadic:
#ifdef HAVE_SCHED_SPORADIC
    spolicy = SCHED_SPORADIC;
    break;
#endif /* HAVE_SCHED_SPORADIC */
  default:
    system_error_check(EINVAL, "get scheduler policy");
    break;
  }

  self_set_rtems_scheduler(*this);
  priority = self_set_rtems_priority(*this);
  if (priority > 0) {
    sched_param.sched_priority = priority;
  }

  system_error_check(::pthread_setschedparam(pid, spolicy, &sched_param),
                     "getting scheduler parameters");
#endif /* RTEMS_THREAD_WINDOWS */
}

void attributes::update() {
#if RTEMS_THREAD_WINDOWS
  const HANDLE handle = ::GetCurrentThread();

  PWSTR desc = nullptr;
  if (SUCCEEDED(::GetThreadDescription(handle, &desc)) && desc != nullptr) {
    const int len = ::WideCharToMultiByte(CP_UTF8, 0, desc, -1, nullptr, 0,
                                          nullptr, nullptr);
    if (len > 1) {
      std::string buf(static_cast<size_t>(len - 1), '\0');
      ::WideCharToMultiByte(CP_UTF8, 0, desc, -1, &buf[0], len, nullptr,
                            nullptr);
      name = buf;
    }
    ::LocalFree(desc);
  }

  ULONG_PTR low = 0;
  ULONG_PTR high = 0;
  ::GetCurrentThreadStackLimits(&low, &high);
  if (high > low) {
    stack_size = static_cast<size_t>(high - low);
  }

  /*
   * The polict and attr fields are private so leave inline.
   */
  const DWORD priority_class = ::GetPriorityClass(::GetCurrentProcess());
  if (priority_class == HIGH_PRIORITY_CLASS ||
      priority_class == REALTIME_PRIORITY_CLASS) {
    policy = sched_fifo;
  } else {
    policy = sched_other;
  }
  attr = sched_inherit;

  const int win_priority = ::GetThreadPriority(handle);
  switch (win_priority) {
  case THREAD_PRIORITY_IDLE:
    priority = 0;
    break;
  case THREAD_PRIORITY_LOWEST:
    priority = 20;
    break;
  case THREAD_PRIORITY_BELOW_NORMAL:
    priority = 40;
    break;
  case THREAD_PRIORITY_NORMAL:
    priority = 50;
    break;
  case THREAD_PRIORITY_ABOVE_NORMAL:
    priority = 60;
    break;
  case THREAD_PRIORITY_HIGHEST:
    priority = 80;
    break;
  case THREAD_PRIORITY_TIME_CRITICAL:
    priority = 99;
    break;
  default:
    priority = 50;
    break;
  }

  /* No RTEMS classic-API concepts (scheduler name / rtems priority)
   * exist on Windows. */
  rtems_priority = -1;
  scheduler.clear();
#else /* RTEMS_THREAD_WINDOWS */
  pthread_t pid = ::pthread_self();

  char buf[64];
  system_error_check(::pthread_getname_np(pid, buf, sizeof(buf)),
                     "getting name");
  name = buf;

  int spolicy;
  struct sched_param sched_param;
  system_error_check(::pthread_getschedparam(pid, &spolicy, &sched_param),
                     "getting scheduler parameters");

  switch (spolicy) {
  case SCHED_OTHER:
    policy = sched_other;
    break;
  case SCHED_FIFO:
    policy = sched_fifo;
    break;
  case SCHED_RR:
    policy = sched_roundrobin;
    break;
#ifdef HAVE_SCHED_SPORADIC
  case SCHED_SPORADIC:
    policy = sched_sporadic;
    break;
#endif /* HAVE_SCHED_SPORADIC */
  default:
    system_error_check(EINVAL, "get scheduler policy");
    break;
  }
  priority = sched_param.sched_priority;

  pthread_attr_t pattr;
  system_error_check(::pthread_attr_init(&pattr), "attribute init");

  system_error_check(pthread_getattr_np(pid, &pattr),
                     "getting thread attributes");
  system_error_check(pthread_attr_getstacksize(&pattr, &stack_size),
                     "getting stack size");
  int inheritsched = 0;
  system_error_check(pthread_attr_getinheritsched(&pattr, &inheritsched),
                     "getting inherited scheduler attribute");

  ::pthread_attr_destroy(&pattr);

  switch (inheritsched) {
  case PTHREAD_INHERIT_SCHED:
    attr = sched_inherit;
    break;
  case PTHREAD_EXPLICIT_SCHED:
    attr = sched_explicit;
    break;
  default:
    system_error_check(EINVAL, "get scheduler attribute");
    break;
  }

#ifdef __rtems__
  rtems_id scheduler_id;
  runtime_error_check(rtems_task_get_scheduler(RTEMS_SELF, &scheduler_id));
#endif /* __rtems__ */
#if HAVE_GET_SCHEDULER_NAME
  char name[5];
  if (!get_scheduler_name(scheduler_id, &name[0])) {
    system_error_check(ENOENT, "get scheduler name");
  }
  scheduler = name;
#endif /* HAVE_GET_SCHEDULER_NAME */

#ifdef __rtems__
  rtems_task_priority prio;
  runtime_error_check(rtems_task_get_priority(RTEMS_SELF, scheduler_id, &prio));
  rtems_priority = static_cast<int>(prio);
#endif /* __rtems__ */
#endif /* RTEMS_THREAD_WINDOWS */
}

attributes& attributes::operator=(const attributes& other) {
  name = other.name;
  priority = other.priority;
  stack_size = other.stack_size;
  attr = other.attr;
  policy = other.policy;
  return *this;
}

bool attributes::operator==(const attributes& other) const {
  return name == other.name && priority == other.priority &&
         stack_size == other.stack_size && attr == other.attr &&
         policy == other.policy;
}

void* thread_generic_entry(void* arg) {
  thread::state_ptr s{static_cast<thread::state_base*>(arg)};
  try {
#if RTEMS_THREAD_WINDOWS
    win32_apply_scheduling(::GetCurrentThread(), s->get_attributes());
#else  /* RTEMS_THREAD_WINDOWS */
    self_set_rtems_priority(s->get_attributes());
    self_set_rtems_scheduler(s->get_attributes());
#endif /* RTEMS_THREAD_WINDOWS */
    s->run();
  } catch (...) {
    std::terminate();
  }
  return nullptr;
}

#if RTEMS_THREAD_WINDOWS
static DWORD WINAPI thread_generic_entry_win32(LPVOID arg) {
  thread_generic_entry(arg);
  return 0;
}
#endif /* RTEMS_THREAD_WINDOWS */

thread& thread::operator=(thread&& thread_) {
  if (joinable()) {
    std::terminate();
  }
  swap(thread_);
  return *this;
}

void thread::swap(thread& thread_) noexcept {
  std::swap(id_, thread_.id_);
  std::swap(id_std_, thread_.id_std_);
}

bool thread::joinable() const noexcept {
  return !(id_ == id());
}

void thread::join() {
  if (!joinable()) {
    system_error_check(EINVAL, "join");
  }
#if RTEMS_THREAD_WINDOWS
  if (::WaitForSingleObject(id_.id_, INFINITE) != WAIT_OBJECT_0) {
    system_error_check(static_cast<int>(::GetLastError()), "join");
  }
  if (!::CloseHandle(id_.id_)) {
    system_error_check(static_cast<int>(::GetLastError()), "join");
  }
#else  /* RTEMS_THREAD_WINDOWS */
  system_error_check(::pthread_join(id_.id_, nullptr), "join");
#endif /* RTEMS_THREAD_WINDOWS */
  id_ = id();
}

void thread::detach() {
  if (!joinable()) {
    system_error_check(EINVAL, "detach");
  }
#if RTEMS_THREAD_WINDOWS
  if (!::CloseHandle(id_.id_)) {
    system_error_check(static_cast<int>(::GetLastError()), "detach");
  }
#else  /* RTEMS_THREAD_WINDOWS */
  system_error_check(::pthread_detach(id_.id_), "detach");
#endif /* RTEMS_THREAD_WINDOWS */
  id_ = id();
}

thread::state_base::~state_base() = default;

void thread::start_thread(thread::state_ptr s) {
#if RTEMS_THREAD_WINDOWS
  const attributes attr = s->get_attributes();

  SIZE_T stack_size = attr.get_stack_size();
  if (stack_size < MINIMUM_STACK_SIZE) {
    stack_size = MINIMUM_STACK_SIZE;
  }

  state_base* raw = s.get();

  const HANDLE handle = ::CreateThread(
      nullptr,                    /* default security attributes */
      stack_size,                 /* initial reserved stack size */
      thread_generic_entry_win32, /* entry point trampoline */
      raw,                        /* parameter: the state_base* */
      STACK_SIZE_PARAM_IS_A_RESERVATION,
      nullptr); /* don't need the Win32 thread id, only the handle */

  if (handle == nullptr) {
    /* Creation failed: s (still holding raw) cleans itself up when
     * this function returns. */
    system_error_check(static_cast<int>(::GetLastError()), "create thread");
    return;
  }

  /* The new thread now owns *raw via thread_generic_entry_win32. */
  s.release();

  if (!attr.get_name().empty()) {
    std::wstring wname(attr.get_name().begin(), attr.get_name().end());
    ::SetThreadDescription(handle, wname.c_str());
  }

  id_ = id(handle);
#else /* RTEMS_THREAD_WINDOWS */
  const attributes attr = s->get_attributes();

  pthread_attr_t pattr;
  system_error_check(::pthread_attr_init(&pattr), "attribute init");

  int spolicy = SCHED_FIFO;
  switch (attr.get_scheduler_policy()) {
  case attributes::sched_other:
    spolicy = SCHED_OTHER;
    break;
  case attributes::sched_roundrobin:
    spolicy = SCHED_RR;
    break;
  case attributes::sched_sporadic:
#ifdef HAVE_SCHED_SPORADIC
    spolicy = SCHED_SPORADIC;
    break;
#endif /* HAVE_SCHED_SPORADIC */
  default:
    spolicy = SCHED_FIFO;
    break;
  }
  system_error_check(::pthread_attr_setschedpolicy(&pattr, spolicy),
                     "set scheduler policy");

  if (attr.get_scheduler_attr() == attributes::sched_inherit) {
    ::pthread_attr_setinheritsched(&pattr, PTHREAD_INHERIT_SCHED);
  } else {
    ::pthread_attr_setinheritsched(&pattr, PTHREAD_EXPLICIT_SCHED);
  }

#ifndef __linux__
  struct sched_param param;
  int prio = attr.get_priority();
#ifdef __rtems__
  prio = self_get_posix_prio_from_rtems_prio(attr);
#endif /* __rtems__ */
  param.sched_priority = prio;
  system_error_check(::pthread_attr_setschedparam(&pattr, &param),
                     "set sched param");

  system_error_check(::pthread_attr_setstacksize(&pattr, attr.get_stack_size()),
                     "set stack size");
#endif /* __linux__ */

  /*
   * Hold the new thread in the state's run handler until the rest of
   * the thread is set up after the create call. If the create fails
   * the exception will destruct the state base else the thread will.
   */
  system_error_check(
      ::pthread_create(&id_.id_, &pattr, thread_generic_entry, s.get()),
      "create thread");

  s.release();

  auto pe = ::pthread_setname_np(id_.id_, attr.get_name().c_str());
  ::pthread_attr_destroy(&pattr);
  system_error_check(pe, "setting thread name");
#endif /* RTEMS_THREAD_WINDOWS */
};
}; // namespace thread
}; // namespace rtems
