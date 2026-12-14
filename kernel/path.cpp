// SPDX-License-Identifier: GPL-3.0-or-later

#include "path.h"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/syscall.h>
#include <sys/xattr.h>
#include <cstdlib>

#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

#include "darwin.h"
#include "log.h"

namespace idroid::path {
namespace {

char g_root[kMax];
char g_shm[kMax + 32];
size_t g_root_len;
char g_cwd[kMax] = "/";

// Appends component c (length n) to the guest path buffer p (length *len).
bool append(char* p, size_t* len, const char* c, size_t n) {
  if (*len + 1 + n + 1 > kMax) return false;
  if (*len == 0 || p[*len - 1] != '/') p[(*len)++] = '/';
  memcpy(p + *len, c, n);
  *len += n;
  p[*len] = 0;
  return true;
}

void pop(char* p, size_t* len) {
  while (*len > 1 && p[*len - 1] != '/') --*len;
  if (*len > 1) --*len;
  p[*len] = 0;
}

// Apfelkern: the shared folder (path.h). Both paths have no slash at their end.
char g_share_host[kMax], g_share_guest[kMax];
size_t g_share_host_len, g_share_guest_len;

bool under(const char* p, const char* top, size_t top_len) {
  return top_len && strncmp(p, top, top_len) == 0 && (p[top_len] == 0 || p[top_len] == '/');
}

bool to_host(const char* guest, char* host) {
  size_t n = strlen(guest);
  if (under(guest, g_share_guest, g_share_guest_len)) {  // Apfelkern
    if (g_share_host_len + n - g_share_guest_len + 1 > kMax) return false;
    memcpy(host, g_share_host, g_share_host_len);
    memcpy(host + g_share_host_len, guest + g_share_guest_len, n - g_share_guest_len + 1);
    return true;
  }
  if (g_root_len + n + 1 > kMax) return false;
  memcpy(host, g_root, g_root_len);
  memcpy(host + g_root_len, guest, n + 1);
  return true;
}

}  // namespace

void set_root(const char* r_in) {
  // Absolute: host paths read back from /proc/self/fd are matched against it.
  char abs[kMax];
  const char* r = realpath(r_in, abs) ? abs : r_in;
  g_root_len = strlen(r);
  while (g_root_len > 1 && r[g_root_len - 1] == '/') --g_root_len;
  memcpy(g_root, r, g_root_len);
  g_root[g_root_len] = 0;
  if (!g_shm[0]) snprintf(g_shm, sizeof g_shm, "%s/../.ikernel-shm", g_root);
}

const char* root() { return g_root; }
size_t root_len() { return g_root_len; }

// Apfelkern: the shared folder.
bool set_share(const char* host_dir, const char* guest) {
  char host[kMax], at[kMax], in_root[kMax];
  struct stat st;
  if (!realpath(host_dir, host) || stat(host, &st) != 0 || !S_ISDIR(st.st_mode)) {
    fprintf(stderr, "ikernel: the shared folder %s is not a folder of the host\n", host_dir);
    return false;
  }
  const size_t host_len = strlen(host);
  if (host_len <= 1 || under(host, g_root, g_root_len) || under(g_root, host, host_len)) {
    fprintf(stderr, "ikernel: the shared folder %s must not hold the root and must not be in it\n", host);
    return false;
  }
  // The place in the guest, with the links of its path resolved: resolve compares with it.
  if (guest[0] != '/' || resolve(guest, false, in_root, at) != 0 || strlen(at) <= 1) {
    fprintf(stderr, "ikernel: %s is not a place for the shared folder\n", guest);
    return false;
  }
  // A folder of the root at the same place, so that the folder above lists the name.
  if (mkdir(in_root, 0755) != 0 && errno != EEXIST) {
    fprintf(stderr, "ikernel: cannot make %s for the shared folder: %s\n", in_root, strerror(errno));
    return false;
  }
  if (lstat(in_root, &st) != 0 || !S_ISDIR(st.st_mode)) {
    fprintf(stderr, "ikernel: %s is in the way of the shared folder\n", in_root);
    return false;
  }
  g_share_host_len = host_len;
  memcpy(g_share_host, host, host_len + 1);
  g_share_guest_len = strlen(at);
  memcpy(g_share_guest, at, g_share_guest_len + 1);
  return true;
}

bool in_share(const char* host) { return host && under(host, g_share_host, g_share_host_len); }
bool is_share_top(const char* host) { return in_share(host) && host[g_share_host_len] == 0; }
const char* share_host() { return g_share_host; }

bool to_guest(const char* host, char* out) {
  const char* rest;
  size_t top = 0;
  if (in_share(host)) {
    rest = host + g_share_host_len;
    top = g_share_guest_len;
    memcpy(out, g_share_guest, top);
  } else if (under(host, g_root, g_root_len)) {
    rest = host + g_root_len;
  } else {
    return false;
  }
  const size_t n = strlen(rest);
  if (top + n + 2 > kMax) return false;
  memcpy(out + top, rest, n + 1);
  if (top + n == 0) strcpy(out, "/");
  return true;
}

void set_shm_parent(const char* dir) {
  char abs[kMax];
  snprintf(g_shm, sizeof g_shm, "%s/.ikernel-shm", realpath(dir, abs) ? abs : dir);
}

const char* shm_dir() { return g_shm; }
// Apfelkern: the working directory of one thread (__pthread_chdir, __pthread_fchdir). The
// copy code of macOS sets one in a work thread and then uses relative paths. A thread
// with none uses the directory of the process.
static thread_local bool t_has_cwd = false;
static thread_local char t_cwd[kMax];

const char* cwd() { return t_has_cwd ? t_cwd : g_cwd; }

int thread_chdir(const char* guest) {
  if (!guest) {
    t_has_cwd = false;
    return 0;
  }
  char host[kMax], resolved[kMax];
  if (int e = resolve(guest, true, host, resolved)) return e;
  struct stat st;
  if (stat(host, &st) != 0) return darwin::err(errno);
  if (!S_ISDIR(st.st_mode)) return darwin::ENOTDIR_;
  strcpy(t_cwd, resolved);
  t_has_cwd = true;
  return 0;
}

int chdir(const char* guest) {
  char host[kMax], resolved[kMax];
  if (int e = resolve(guest, true, host, resolved)) return e;
  struct stat st;
  if (stat(host, &st) != 0) return darwin::err(errno);
  if (!S_ISDIR(st.st_mode)) return darwin::ENOTDIR_;
  strcpy(g_cwd, resolved);
  return 0;
}

int resolve(const char* guest, bool follow_last, char* host_out, char* guest_out,
            const char* base) {
  // pending: the rest of the path still to walk; out: the resolved guest prefix.
  char pending[kMax], out[kMax], link[kMax], tmp[kMax];
  // Apfelkern: a null path is EFAULT, as XNU answers it. Xcode calls statfs64 with one.
  if (!guest) return darwin::EFAULT_;
  size_t plen = strlen(guest);
  if (plen >= kMax) return darwin::ENAMETOOLONG_;
  if (plen == 0) return darwin::ENOENT_;
  memcpy(pending, guest, plen + 1);
  size_t olen;
  if (guest[0] == '/') {
    out[0] = '/'; out[1] = 0; olen = 1;
  } else {
    const char* b = base ? base : cwd();  // Apfelkern: the thread can have its own
    olen = strlen(b);
    memcpy(out, b, olen + 1);
  }
  int links = 0;
  size_t pos = 0;
  while (true) {
    while (pending[pos] == '/') ++pos;
    if (!pending[pos]) break;
    size_t end = pos;
    while (pending[end] && pending[end] != '/') ++end;
    size_t n = end - pos;
    bool last = true;
    for (size_t k = end; pending[k]; ++k)
      if (pending[k] != '/') { last = false; break; }
    // "." and ".." are entries of a directory: what they follow has to be one. A file
    // before them is ENOTDIR, as XNU's namei answers, and one that is not there ENOENT.
    if ((n == 1 && pending[pos] == '.') || (n == 2 && pending[pos] == '.' && pending[pos + 1] == '.')) {
      if (!to_host(out, tmp)) return darwin::ENAMETOOLONG_;
      struct stat st;
      if (lstat(tmp, &st) != 0) return darwin::err(errno);
      if (!S_ISDIR(st.st_mode)) return darwin::ENOTDIR_;
      if (n == 2) pop(out, &olen);
      pos = end;
      continue;
    }
    size_t saved = olen;
    if (!append(out, &olen, pending + pos, n)) return darwin::ENAMETOOLONG_;
    pos = end;
    if (last && !follow_last) break;
    if (!to_host(out, tmp)) return darwin::ENAMETOOLONG_;
    struct stat st;
    if (lstat(tmp, &st) != 0 || !S_ISLNK(st.st_mode)) continue;
    if (++links > 32) return darwin::ELOOP_;
    ssize_t ln = readlink(tmp, link, sizeof link - 1);
    if (ln <= 0) continue;
    link[ln] = 0;
    // New pending = link target + rest of the old pending.
    size_t rest = strlen(pending + pos);
    if (static_cast<size_t>(ln) + rest + 1 >= kMax) return darwin::ENAMETOOLONG_;
    memmove(pending + ln, pending + pos, rest + 1);
    memcpy(pending, link, ln);
    pos = 0;
    if (link[0] == '/') { out[0] = '/'; out[1] = 0; olen = 1; }
    else { olen = saved; out[olen] = 0; if (olen == 0) { out[0] = '/'; out[1] = 0; olen = 1; } }
  }
  if (guest_out) memcpy(guest_out, out, olen + 1);
  // Device nodes are the host's (null, zero, random, urandom, tty, ...).
  if (strncmp(out, "/dev/", 5) == 0 && olen < kMax) {
    memcpy(host_out, out, olen + 1);
    return 0;
  }
  if (!to_host(out, host_out)) return darwin::ENAMETOOLONG_;
  ILOG(kPath, "path %s -> %s", guest, host_out);
  return 0;
}

namespace {

bool network_cache_link(const char* src, const char* dst) {
  const char* cache = strstr(src, "/NetworkCache/");
  const char* blobs = cache ? strstr(cache, "/Blobs/") : nullptr;
  if (!blobs || strncmp(src, dst, blobs - src)) return false;
  std::string_view record(dst + (blobs - src));
  return record.starts_with("/Records/") && record.ends_with("-blob");
}

// WebKit counts each immutable body once via Blobs and deletes it when only
// that name remains. Android can deny hard links, so give the hash and records
// aliases to one file outside WebKit's non-recursive scan of Blobs.
int publish_blob(int fd, const char* src, const char* dst) {
  std::string body = src;
  uint32_t links = 1;
  if (body.find("/Blobs/.idroid/") != std::string::npos) {
    if (fgetxattr(fd, darwin::kBlobLinks, &links, sizeof links) != sizeof links) return EIO;
  } else {
    struct stat st;
    if (fstat(fd, &st)) return errno;
    if (!S_ISREG(st.st_mode) || st.st_nlink != 1) return EACCES;
    std::string parent = body.substr(0, body.rfind('/') + 1);
    std::string dir = parent + ".idroid";
    std::string target = ".idroid/" + std::to_string(st.st_ino);
    body = parent + target;
    if (mkdir(dir.c_str(), 0700) && errno != EEXIST) return errno;
    if (lstat(dir.c_str(), &st) || !S_ISDIR(st.st_mode)) return ENOTDIR;
    if (fsetxattr(fd, darwin::kBlobLinks, &links, sizeof links, 0)) return errno;
    // Exchange the file and its alias without a window where the hash is missing.
    if (symlink(target.c_str(), body.c_str())) return errno;
    if (syscall(SYS_renameat2, AT_FDCWD, src, AT_FDCWD, body.c_str(), 2 /*RENAME_EXCHANGE*/)) {
      int error = errno;
      unlink(body.c_str());
      return error;
    }
  }
  if (symlink(body.c_str() + g_root_len, dst)) return errno;
  ++links;
  if (!fsetxattr(fd, darwin::kBlobLinks, &links, sizeof links, 0)) return 0;
  int error = errno;
  unlink(dst);
  return error;
}

}  // namespace

int link_fallback(const char* src, const char* dst, int error) {
  if (error != EACCES && error != EPERM) return error;
  if (strncmp(src, g_root, g_root_len) || !network_cache_link(src, dst)) return error;
  struct stat st;
  if (!lstat(dst, &st)) return EEXIST;
  int fd = open(src, O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) return errno;
  error = flock(fd, LOCK_EX) ? errno : publish_blob(fd, src, dst);
  close(fd);
  return error;
}

int unlink_file(const char* name) {
  if (!strstr(name, "/NetworkCache/") || strncmp(name, g_root, g_root_len) ||
      (!strstr(name, "/Blobs/") && !std::string_view(name).ends_with("-blob")))
    return unlink(name);
  char body[kMax];
  if (resolve(name + g_root_len, true, body) || !strcmp(body, name)) return unlink(name);
  const char* backing = strstr(body, "/Blobs/.idroid/");
  if (!backing || strncmp(body, name, backing - body)) return unlink(name);
  int fd = open(body, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0) return errno == ENOENT ? unlink(name) : -1;
  uint32_t links;
  int error = 0;
  if (flock(fd, LOCK_EX)) error = errno;
  else if (fgetxattr(fd, darwin::kBlobLinks, &links, sizeof links) != sizeof links || !links) {
    error = unlink(name) ? errno : 0;
  } else {
    --links;
    if (fsetxattr(fd, darwin::kBlobLinks, &links, sizeof links, 0)) error = errno;
    else if (unlink(name)) {
      error = errno;
      ++links;
      fsetxattr(fd, darwin::kBlobLinks, &links, sizeof links, 0);
    } else if (!links && unlink(body)) error = errno;
  }
  close(fd);
  if (!error) return 0;
  errno = error;
  return -1;
}

}  // namespace idroid::path
