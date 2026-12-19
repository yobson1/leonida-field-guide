#include <cstdio>
#include <dlfcn.h>
#include <pengvin_mod.h>

int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  auto *module = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  if (!module) {
    std::puts(dlerror());
    return 1;
  }
  using Entry = bool (*)(const pengvin_host_api_t *, pengvin_mod_callbacks_t *);
  auto entry = reinterpret_cast<Entry>(dlsym(module, "pengvin_mod_entry"));
  bool ok = entry && !entry(nullptr, nullptr);
  dlclose(module);
  return ok ? 0 : 1;
}
