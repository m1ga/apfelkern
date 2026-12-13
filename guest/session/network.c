// SPDX-License-Identifier: GPL-3.0-or-later
// The network service of the guest. The kernel writes the IPv4 address, the mask, the
// router and the DNS servers of the host to /Library/Application Support/Apfelkern/host-network
// (kernel/arch/x86_64/hostnet.cpp, which describes the file). This part gives them to
// configd as the service of en0, in configd's store:
//
//   State:/Network/Service/dev.apfelkern.en0/IPv4   Addresses, SubnetMasks, InterfaceName, Router
//   State:/Network/Service/dev.apfelkern.en0/DNS    ServerAddresses
//
// configd then makes the service the primary one and publishes the global DNS
// configuration, and mDNSResponder asks these servers. Without it no name resolves in the
// guest, while a connection by address works. The DNS daemon of iDroid
// (guest/dns/idroid-dns.c) publishes the same two keys, with itself as the server.
//
// The caller must be root: configd lets only root or a program with an entitlement write
// its store. No header of Apple's is used. The functions are public ones of CoreFoundation
// and SystemConfiguration, found by their names.
typedef unsigned long usize;
typedef long isize;

extern void* dlopen(const char* path, int mode);
extern void* dlsym(void* image, const char* name);
extern int open(const char* path, int flags, ...);
extern isize read(int fd, void* buffer, usize size);
extern int close(int fd);
extern int dprintf(int, const char*, ...);

enum { kUTF8 = 0x08000100 };  // kCFStringEncodingUTF8
enum { kMostServers = 4 };

static void* (*string_create)(void* allocator, const char* text, unsigned encoding);
static void* (*array_create)(void* allocator, const void** values, long count, const void* callbacks);
static void* (*dictionary_create)(void* allocator, const void** keys, const void** values, long count,
                                  const void* key_callbacks, const void* value_callbacks);
static const void* array_callbacks;
static const void* key_callbacks;
static const void* value_callbacks;

static void* string(const char* text) { return string_create(0, text, kUTF8); }
static void* array(const void** values, long count) { return array_create(0, values, count, array_callbacks); }
static void* dictionary(const void** keys, const void** values, long count) {
  return dictionary_create(0, keys, values, count, key_callbacks, value_callbacks);
}

// The value of a line "KEY VALUE" that starts at `line`, copied to `out`. 0: another key.
static int value_of(const char* line, const char* key, char* out, usize cap) {
  while (*key && *line == *key) ++line, ++key;
  if (*key || *line != ' ') return 0;
  ++line;
  usize n = 0;
  while (line[n] && line[n] != '\n' && n + 1 < cap) out[n] = line[n], ++n;
  out[n] = 0;
  return n > 0;
}

void network_publish(void) {
  static char text[1024];
  int fd = open("/Library/Application Support/Apfelkern/host-network", 0);
  if (fd < 0) {
    dprintf(2, "apfelkern-session: network: the kernel wrote no network of the host\n");
    return;
  }
  isize size = read(fd, text, sizeof text - 1);
  close(fd);
  if (size <= 0) return;
  text[size] = 0;

  static char address[64], mask[64], router[64], servers[kMostServers][64];
  int server_count = 0;
  for (const char* line = text; *line;) {
    value_of(line, "address", address, sizeof address);
    value_of(line, "mask", mask, sizeof mask);
    value_of(line, "router", router, sizeof router);
    if (server_count < kMostServers && value_of(line, "nameserver", servers[server_count], 64)) ++server_count;
    while (*line && *line != '\n') ++line;
    if (*line) ++line;
  }
  if (!address[0] || !mask[0]) return;

  void* cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation", 1);
  void* sc = dlopen("/System/Library/Frameworks/SystemConfiguration.framework/Versions/A/SystemConfiguration", 1);
  if (!cf || !sc) return;
  string_create = dlsym(cf, "CFStringCreateWithCString");
  array_create = dlsym(cf, "CFArrayCreate");
  dictionary_create = dlsym(cf, "CFDictionaryCreate");
  array_callbacks = dlsym(cf, "kCFTypeArrayCallBacks");
  key_callbacks = dlsym(cf, "kCFTypeDictionaryKeyCallBacks");
  value_callbacks = dlsym(cf, "kCFTypeDictionaryValueCallBacks");
  void* (*store_create)(void* allocator, void* name, void* callout, void* context) = dlsym(sc, "SCDynamicStoreCreate");
  unsigned char (*store_set)(void* store, void* set, void* remove, void* notify) = dlsym(sc, "SCDynamicStoreSetMultiple");
  int (*error)(void) = dlsym(sc, "SCError");
  if (!string_create || !array_create || !dictionary_create || !array_callbacks || !key_callbacks ||
      !value_callbacks || !store_create || !store_set)
    return;

  const void* one;
  one = string(address);
  void* addresses = array(&one, 1);
  one = string(mask);
  void* masks = array(&one, 1);
  const void* ipv4_keys[4] = {string("Addresses"), string("SubnetMasks"), string("InterfaceName"), string("Router")};
  const void* ipv4_values[4] = {addresses, masks, string("en0"), router[0] ? string(router) : 0};
  void* ipv4 = dictionary(ipv4_keys, ipv4_values, router[0] ? 4 : 3);

  const void* server_strings[kMostServers];
  for (int i = 0; i < server_count; ++i) server_strings[i] = string(servers[i]);
  const void* dns_keys[1] = {string("ServerAddresses")};
  const void* dns_values[1] = {array(server_strings, server_count)};
  void* dns = dictionary(dns_keys, dns_values, 1);

  const void* keys[2] = {string("State:/Network/Service/dev.apfelkern.en0/IPv4"),
                         string("State:/Network/Service/dev.apfelkern.en0/DNS")};
  const void* values[2] = {ipv4, dns};
  void* both = dictionary(keys, values, server_count ? 2 : 1);
  void* store = store_create(0, string("dev.apfelkern.session"), 0, 0);
  if (!store || !store_set(store, both, 0, 0)) {
    dprintf(2, "apfelkern-session: network: configd did not take the service of en0 (error %d)\n", error ? error() : -1);
    return;
  }
  dprintf(2, "apfelkern-session: network: en0 has the address of the host and %d DNS servers\n", server_count);
}
