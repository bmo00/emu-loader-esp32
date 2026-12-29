#include "secret.h"

#include "nvs.h"
#include "nvs_flash.h"

#define SECRET_PARTITION "ldrnvs"
#define SECRET_NAMESPACE "loader"  // also the one of the list of Bluetooth devices (bt.cpp)

namespace {
// The namespace open, with the partition started for it if Bluetooth has not
class Secrets {
public:
  explicit Secrets(nvs_open_mode_t mode) {
    esp_err_t e = nvs_open_from_partition(SECRET_PARTITION, SECRET_NAMESPACE, mode, &handle);
    if (e == ESP_ERR_NVS_NOT_INITIALIZED || e == ESP_ERR_NVS_PART_NOT_FOUND) {
      started = nvs_flash_init_partition(SECRET_PARTITION) == ESP_OK;
      if (started) e = nvs_open_from_partition(SECRET_PARTITION, SECRET_NAMESPACE, mode, &handle);
    }
    open = e == ESP_OK;
  }
  Secrets(Secrets const &) = delete;
  Secrets & operator=(Secrets const &) = delete;
  ~Secrets() {
    if (open) nvs_close(handle);
    if (started) nvs_flash_deinit_partition(SECRET_PARTITION);
  }

  nvs_handle_t handle = 0;
  bool open = false;

private:
  bool started = false;
};
}  // namespace

std::string secretRead(const char * key) {
  Secrets s(NVS_READONLY);
  size_t size = 0;  // with its end. Any length: loader.ini can bring one that is too long, and it is not lost
  if (!s.open || nvs_get_str(s.handle, key, nullptr, &size) != ESP_OK || !size) return "";
  std::string value(size, 0);
  if (nvs_get_str(s.handle, key, &value[0], &size) != ESP_OK) return "";
  value.resize(size - 1);
  return value;
}

bool secretWrite(const char * key, std::string const & value) {
  Secrets s(NVS_READWRITE);
  return s.open && nvs_set_str(s.handle, key, value.c_str()) == ESP_OK && nvs_commit(s.handle) == ESP_OK;
}
