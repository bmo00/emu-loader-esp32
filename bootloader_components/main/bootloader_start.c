// Copyright 2015-2019 Espressif Systems (Shanghai) PTE LTD
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include <stdbool.h>
#include <string.h>
#include "esp_log.h"
#include "bootloader_init.h"
#include "bootloader_utility.h"
#include "bootloader_common.h"
#include "bootloader_hooks.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/rtc.h"
#include "soc/efuse_reg.h"
#include "esp32/rom/spi_flash.h"
#include "esp_rom_sys.h"
#include "bootloader_flash_priv.h"
#include "esp_flash_partitions.h"
#include "bootrecord.h"

static const char *TAG = "boot";

static int select_partition_number(bootloader_state_t *bs);

static void force_vddsdio_3v3(void)
{
    rtc_vddsdio_config_t cfg = rtc_vddsdio_get_config();
    if (cfg.tieh == RTC_VDDSDIO_TIEH_3_3V) {
        return;
    }
    uint32_t id = g_rom_flashchip.device_id;
    bool pico = bootloader_common_get_chip_ver_pkg() == EFUSE_RD_CHIP_VER_PKG_ESP32PICOD4;
    if (!pico && ((id >> 8) & 0xFF) != 0x40) {
        ESP_LOGW(TAG, "flash at 1.8 V, id %06x not a known 3.3 V part: left as it is", id);
        return;
    }
    cfg.force = 1;
    cfg.enable = 1;
    cfg.tieh = RTC_VDDSDIO_TIEH_3_3V;
    rtc_vddsdio_set_config(cfg);
    esp_rom_delay_us(10);
    ESP_LOGW(TAG, "flash and PSRAM at 1.8 V (GPIO12 high at reset): set to 3.3 V");
}
static int selected_boot_partition(const bootloader_state_t *bs);

// "An emulator was started": the last words of the RTC slow memory, which keep their value through a
// reset of the whole chip and lose it without power. Away from the program of the PS/2 coprocessor
// (its first 4 KB) and from the variables that programs keep there (right after it)
#define EMULATOR_MARK ((volatile uint32_t *)0x50001FF0)
#define EMULATOR_MAGIC 0x454D5531u

static bool emulator_was_started(void)
{
    return EMULATOR_MARK[0] == EMULATOR_MAGIC && EMULATOR_MARK[1] == ~EMULATOR_MAGIC;
}

static void note_start(bool emulator)
{
    EMULATOR_MARK[0] = emulator ? EMULATOR_MAGIC : 0;
    EMULATOR_MARK[1] = emulator ? ~EMULATOR_MAGIC : 0;
}

/*
 * We arrive here after the ROM bootloader finished loading this second stage bootloader from flash.
 * The hardware is mostly uninitialized, flash cache is down and the app CPU is in reset.
 * We do have a stack, so we can do the initialization in C.
 */
void __attribute__((noreturn)) call_start_cpu0(void)
{
    // (0. Call the before-init hook, if available)
    if (bootloader_before_init) {
        bootloader_before_init();
    }

    // 1. Hardware initialization
    if (bootloader_init() != ESP_OK) {
        bootloader_reset();
    }

    // 1.0 The flash and the PSRAM at 3.3 V (main/vddsdio.h): with the SD card in, GPIO12 can be high at
    // power on or at the reset button, and the chip gives them 1.8 V; the PSRAM is then not found, by
    // the loader or by the emulators. Only for 3.3 V flash: the ESP32-PICO-D4, or a JEDEC id with 0x40
    // in its second byte (0x60 is the 1.8 V series)
    force_vddsdio_3v3();

    // (1.1 Call the after-init hook, if available)
    if (bootloader_after_init) {
        bootloader_after_init();
    }

#ifdef CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP
    // If this boot is a wake up from the deep sleep then go to the short way,
    // try to load the application which worked before deep sleep.
    // It skips a lot of checks due to it was done before (while first boot).
    bootloader_utility_load_boot_image_from_deep_sleep();
    // If it is not successful try to load an application as usual.
#endif

    // 2. Select the number of boot partition
    bootloader_state_t bs = {0};
    int boot_index = select_partition_number(&bs);
    if (boot_index == INVALID_INDEX) {
        bootloader_reset();
    }

    // 3. Load the app image for booting
    bootloader_utility_load_boot_image(&bs, boot_index);
}

// ---- boards with more than 4 MB of flash, with slots (main/slots.h, main/bootrecord.h). The table of
// 4 MB has none: selected_boot_partition() does everything there

#define MAX_SLOTS 16
#define FIRST_LOADER_SLOT 1  // where the loader is when the slots are made

typedef struct {
    esp_partition_pos_t slot[MAX_SLOTS];
    esp_partition_pos_t state;  // ldrstate
} slots_t;

static bool find_slots(slots_t *s)
{
    memset(s, 0, sizeof(*s));
    const esp_partition_info_t *t = bootloader_mmap(ESP_PARTITION_TABLE_OFFSET, ESP_PARTITION_TABLE_MAX_LEN);
    if (!t) {
        return false;
    }
    bool any = false;
    for (int i = 0; i < ESP_PARTITION_TABLE_MAX_ENTRIES && t[i].magic == ESP_PARTITION_MAGIC; i++) {
        if (t[i].type == PART_TYPE_APP && t[i].subtype >= SLOT_SUBTYPE && t[i].subtype < SLOT_SUBTYPE + MAX_SLOTS) {
            s->slot[t[i].subtype - SLOT_SUBTYPE] = t[i].pos;
            any = true;
        } else if (t[i].type == PART_TYPE_DATA && t[i].subtype == 0x40) {
            s->state = t[i].pos;
        }
    }
    bootloader_munmap(t);
    return any;
}

static esp_partition_pos_t slot_at(const slots_t *s, uint8_t n)
{
    esp_partition_pos_t none = { 0 };
    return n < MAX_SLOTS ? s->slot[n] : none;
}

// The loader goes in the place of the factory app and the program to start, if any, in the one of
// ota_0: bootloader_utility_load_boot_image() then falls back from the second to the first
static int selected_slot(bootloader_state_t *bs, const slots_t *s)
{
    boot_record_t copy[2];
    int n = -1;
    if (s->state.offset != 0 &&
            bootloader_flash_read(s->state.offset + BOOT_RECORD_OFFSET, &copy[0], sizeof(copy[0]), true) == ESP_OK &&
            bootloader_flash_read(s->state.offset + BOOT_RECORD_OFFSET + BOOT_RECORD_SECTOR, &copy[1], sizeof(copy[1]), true) == ESP_OK) {
        n = boot_record_pick(copy);
    }
    uint8_t loader = n < 0 ? FIRST_LOADER_SLOT : copy[n].loader;
    uint8_t trial = n < 0 ? BOOT_NO_SLOT : copy[n].trial;
    uint8_t emulator = n < 0 ? BOOT_NO_SLOT : copy[n].emulator;
    if (n < 0) {
        ESP_LOGW(TAG, "no boot record: the loader is taken from slot %d", loader);
    }
    bs->factory = slot_at(s, loader);
    memset(bs->ota, 0, sizeof(bs->ota));
    bs->app_count = 1;

    uint32_t mark = REG_READ(RTC_CNTL_STORE0_REG);
    if (mark == 0x4C445231u) {
        REG_WRITE(RTC_CNTL_STORE0_REG, 0);
        return FACTORY_INDEX;
    }
    RESET_REASON reason = bootloader_common_get_reset_reason(0);
    if (reason == POWERON_RESET || reason == RTCWDT_BROWN_OUT_RESET ||
            (reason == RTCWDT_RTC_RESET && !emulator_was_started())) {
        return FACTORY_INDEX;
    }
    // A new loader on trial: its starts are counted, and after 3 without confirming the one before is back
    if ((mark & 0xFFFFFF00u) == 0x55504400u) {
        uint32_t starts = (mark & 0xFF) + 1;
        if (starts > 3 || slot_at(s, trial).size == 0) {
            REG_WRITE(RTC_CNTL_STORE0_REG, 0);
            ESP_LOGW(TAG, "new loader not confirmed: back to the one before");
            return FACTORY_INDEX;
        }
        REG_WRITE(RTC_CNTL_STORE0_REG, (mark & 0xFFFFFF00u) | starts);
        bs->ota[0] = slot_at(s, trial);
        return 0;
    }
    bs->ota[0] = slot_at(s, emulator);
    return bs->ota[0].size != 0 ? 0 : FACTORY_INDEX;
}

// Select the number of boot partition
static int select_partition_number(bootloader_state_t *bs)
{
    // 1. Load partition table
    if (!bootloader_utility_load_partition_table(bs)) {
        ESP_LOGE(TAG, "load partition table error!");
        return INVALID_INDEX;
    }

    // 2. Select the number of boot partition
    slots_t slots;
    int boot_index = find_slots(&slots) ? selected_slot(bs, &slots) : selected_boot_partition(bs);
    note_start(boot_index >= 0);
    return boot_index;
}

/*
 * Selects a boot partition.
 * The conditions for switching to another firmware are checked.
 */
static int selected_boot_partition(const bootloader_state_t *bs)
{
    // The loader asks to come back to itself (see main/restart.h)
    if (REG_READ(RTC_CNTL_STORE0_REG) == 0x4C445231u && bs->factory.offset != 0) {
        REG_WRITE(RTC_CNTL_STORE0_REG, 0);
        return FACTORY_INDEX;
    }
    // A new loader being installed from esp0 (main/restart.h, LOADER_UPDATE_MAGIC): its starts are
    // counted; after 3 that did not come to install it (it restarts or crashes before), back to the
    // loader partition, which still holds the version before
    uint32_t mark = REG_READ(RTC_CNTL_STORE0_REG);
    if ((mark & 0xFFFFFF00u) == 0x55504400u && bs->factory.offset != 0) {
        uint32_t starts = (mark & 0xFF) + 1;
        if (starts > 3) {
            REG_WRITE(RTC_CNTL_STORE0_REG, 0);
            ESP_LOGW(TAG, "new loader started %u times without installing itself: back to the loader", starts - 1);
            return FACTORY_INDEX;
        }
        REG_WRITE(RTC_CNTL_STORE0_REG, (mark & 0xFFFFFF00u) | starts);
    }
    // Loader: power on or reset button (EN) always opens the menu (factory partition).
    // So does a power on that the chip reports as something else: a brownout (the supply dips while the
    // board is switched on), or RTCWDT_RTC_RESET (the ROM could not read the flash at its first try, and
    // its watchdog reset the chip). The last one is also how ESPectrum restarts itself (F12, a change of
    // machine): with the mark of an emulator started since the power on, it follows otadata
    RESET_REASON reason = bootloader_common_get_reset_reason(0);
    bool power_on = reason == POWERON_RESET || reason == RTCWDT_BROWN_OUT_RESET ||
                    (reason == RTCWDT_RTC_RESET && !emulator_was_started());
    if (power_on && bs->factory.offset != 0) {
        return FACTORY_INDEX;
    }
    int boot_index = bootloader_utility_get_selected_boot_partition(bs);
    if (boot_index == INVALID_INDEX) {
        return boot_index; // Unrecoverable failure (not due to corrupt ota data or bad partition contents)
    }
    if (bootloader_common_get_reset_reason(0) != DEEPSLEEP_RESET) {
        // Factory firmware.
#ifdef CONFIG_BOOTLOADER_FACTORY_RESET
        bool reset_level = false;
#if CONFIG_BOOTLOADER_FACTORY_RESET_PIN_HIGH
        reset_level = true;
#endif
        if (bootloader_common_check_long_hold_gpio_level(CONFIG_BOOTLOADER_NUM_PIN_FACTORY_RESET, CONFIG_BOOTLOADER_HOLD_TIME_GPIO, reset_level) == GPIO_LONG_HOLD) {
            ESP_LOGI(TAG, "Detect a condition of the factory reset");
            bool ota_data_erase = false;
#ifdef CONFIG_BOOTLOADER_OTA_DATA_ERASE
            ota_data_erase = true;
#endif
            const char *list_erase = CONFIG_BOOTLOADER_DATA_FACTORY_RESET;
            ESP_LOGI(TAG, "Data partitions to erase: %s", list_erase);
            if (bootloader_common_erase_part_type_data(list_erase, ota_data_erase) == false) {
                ESP_LOGE(TAG, "Not all partitions were erased");
            }
            return bootloader_utility_get_selected_boot_partition(bs);
        }
#endif
        // TEST firmware.
#ifdef CONFIG_BOOTLOADER_APP_TEST
        if (bootloader_common_check_long_hold_gpio(CONFIG_BOOTLOADER_NUM_PIN_APP_TEST, CONFIG_BOOTLOADER_HOLD_TIME_GPIO) == 1) {
            ESP_LOGI(TAG, "Detect a boot condition of the test firmware");
            if (bs->test.offset != 0) {
                boot_index = TEST_APP_INDEX;
                return boot_index;
            } else {
                ESP_LOGE(TAG, "Test firmware is not found in partition table");
                return INVALID_INDEX;
            }
        }
#endif
        // Customer implementation.
        // if (gpio_pin_1 == true && ...){
        //     boot_index = required_boot_partition;
        // } ...
    }
    return boot_index;
}

// Return global reent struct if any newlib functions are linked to bootloader
struct _reent *__getreent(void)
{
    return _GLOBAL_REENT;
}
