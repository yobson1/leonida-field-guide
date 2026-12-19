#include "game.hpp"

namespace guide {
const pengvin_host_api_t *host{};
void logLine(const char *msg) {
  host->log(host->ctx, PENGVIN_LOG_INFO,
            {reinterpret_cast<const uint8_t *>(msg), strlen(msg)});
}
void stage(const char *msg) {
  static std::string last;
  if (last != msg) {
    logLine(msg);
    last = msg;
  }
}

} // namespace guide
