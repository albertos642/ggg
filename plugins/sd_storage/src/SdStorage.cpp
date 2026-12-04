/**
 * @file SdStorage.cpp
 * @brief Implementation of SPI microSD FATFS storage backend for GGG.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/SdStorage.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#include <direct.h>
#endif

#if defined(ESP_PLATFORM)
#include <esp_vfs_fat.h>
#include <esp_log.h>
#include <sdmmc_cmd.h>
#include <driver/sdspi_host.h>
#include <driver/spi_common.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace ggg {
namespace plugins {

bool PosixDirectorySdHal::mount(const char* mountPoint) {
    if (!mountPoint || mountPoint[0] == '\0') {
        return false;
    }
#if !defined(ESP_PLATFORM)
    struct stat st;
    if (stat(mountPoint, &st) != 0) {
#if defined(_WIN32)
        if (_mkdir(mountPoint) != 0) {
            return false;
        }
#else
        if (mkdir(mountPoint, 0755) != 0) {
            return false;
        }
#endif
    }
#endif
    _mounted = true;
    return true;
}

bool PosixDirectorySdHal::createEmptyFile(const char* path) {
    if (!_mounted || !path) {
        return false;
    }
    FILE* f = fopen(path, "wb");
    if (!f) {
        return false;
    }
    fclose(f);
    return true;
}

size_t PosixDirectorySdHal::writeBytesAt(const char* path, size_t offset, const uint8_t* data, size_t len, size_t* outNewSize) {
    if (!_mounted || !path || !data || len == 0) {
        return 0;
    }
    FILE* f = fopen(path, "r+b");
    if (!f) {
        f = fopen(path, "w+b");
    }
    if (!f) {
        return 0;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 0;
    }
    long curEnd = ftell(f);
    if (curEnd < 0) {
        curEnd = 0;
    }

    // Pad zero gap if writing past current EOF (random-access out-of-order support)
    if (offset > static_cast<size_t>(curEnd)) {
        size_t gap = offset - static_cast<size_t>(curEnd);
        uint8_t zeros[32];
        memset(zeros, 0, sizeof(zeros));
        while (gap > 0) {
            size_t chunk = (gap < sizeof(zeros)) ? gap : sizeof(zeros);
            fwrite(zeros, 1, chunk, f);
            gap -= chunk;
        }
    }

    if (fseek(f, static_cast<long>(offset), SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    size_t written = fwrite(data, 1, len, f);
    fflush(f);

    if (fseek(f, 0, SEEK_END) == 0) {
        long finalSize = ftell(f);
        if (outNewSize && finalSize >= 0) {
            *outNewSize = static_cast<size_t>(finalSize);
        }
    }
    fclose(f);
    return written;
}

size_t PosixDirectorySdHal::readBytesAt(const char* path, size_t offset, uint8_t* dest, size_t len) {
    if (!_mounted || !path || !dest || len == 0) {
        return 0;
    }
    FILE* f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    if (fseek(f, static_cast<long>(offset), SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    size_t rd = fread(dest, 1, len, f);
    fclose(f);
    return rd;
}

size_t PosixDirectorySdHal::getFileSize(const char* path) {
    if (!_mounted || !path) {
        return 0;
    }
    struct stat st;
    if (stat(path, &st) != 0) {
        return 0;
    }
    return static_cast<size_t>(st.st_size);
}

bool PosixDirectorySdHal::renameFile(const char* oldPath, const char* newPath) {
    if (!_mounted || !oldPath || !newPath) {
        return false;
    }
    ::remove(newPath);
    return (::rename(oldPath, newPath) == 0);
}

bool PosixDirectorySdHal::removeFile(const char* path) {
    if (!_mounted || !path) {
        return false;
    }
    return (::remove(path) == 0);
}

#if defined(ESP_PLATFORM)
class EspIdfFatFsSdHal : public PosixDirectorySdHal {
private:
    sdmmc_card_t* _card = nullptr;
    char _mountPath[64] = {};

public:
    bool mount(const char* mountPoint) override {
        if (!mountPoint || mountPoint[0] == '\0') {
            return false;
        }
        strncpy(_mountPath, mountPoint, sizeof(_mountPath) - 1);
        _mountPath[sizeof(_mountPath) - 1] = '\0';

        int hostId = 3;
        int pinCs = 14;
        int pinSck = 12;
        int pinMosi = 11;
        int pinMiso = 13;
        int pinCd = -1;
#if defined(CONFIG_GGG_SD_SPI_HOST)
        hostId = CONFIG_GGG_SD_SPI_HOST;
#endif
#if defined(CONFIG_GGG_SD_PIN_CS)
        pinCs = CONFIG_GGG_SD_PIN_CS;
#endif
#if defined(CONFIG_GGG_SD_PIN_SCK)
        pinSck = CONFIG_GGG_SD_PIN_SCK;
#endif
#if defined(CONFIG_GGG_SD_PIN_MOSI)
        pinMosi = CONFIG_GGG_SD_PIN_MOSI;
#endif
#if defined(CONFIG_GGG_SD_PIN_MISO)
        pinMiso = CONFIG_GGG_SD_PIN_MISO;
#endif
#if defined(CONFIG_GGG_SD_PIN_CD)
        pinCd = CONFIG_GGG_SD_PIN_CD;
#endif

        if (pinCd >= 0) {
            gpio_set_direction(static_cast<gpio_num_t>(pinCd), GPIO_MODE_INPUT);
            gpio_set_pull_mode(static_cast<gpio_num_t>(pinCd), GPIO_PULLUP_ONLY);
            ESP_LOGI("SdStorage", "SD SPI init: host=%d CS=%d SCK=%d MOSI=%d MISO=%d CD=%d (level=%d)",
                     hostId, pinCs, pinSck, pinMosi, pinMiso, pinCd, gpio_get_level(static_cast<gpio_num_t>(pinCd)));
        } else {
            ESP_LOGI("SdStorage", "SD SPI init: host=%d CS=%d SCK=%d MOSI=%d MISO=%d CD=disabled",
                     hostId, pinCs, pinSck, pinMosi, pinMiso);
        }

        gpio_set_direction(static_cast<gpio_num_t>(pinCs), GPIO_MODE_OUTPUT);
        gpio_set_level(static_cast<gpio_num_t>(pinCs), 1);
        gpio_set_pull_mode(static_cast<gpio_num_t>(pinCs), GPIO_PULLUP_ONLY);
        gpio_set_pull_mode(static_cast<gpio_num_t>(pinMiso), GPIO_PULLUP_ONLY);
        gpio_set_pull_mode(static_cast<gpio_num_t>(pinMosi), GPIO_PULLUP_ONLY);
        vTaskDelay(pdMS_TO_TICKS(100));

        spi_host_device_t spiHost = (hostId == 2) ? SPI2_HOST : SPI3_HOST;
        spi_bus_config_t busCfg = {};
        busCfg.mosi_io_num = pinMosi;
        busCfg.miso_io_num = pinMiso;
        busCfg.sclk_io_num = pinSck;
        busCfg.quadwp_io_num = -1;
        busCfg.quadhd_io_num = -1;
        busCfg.max_transfer_sz = 4096;

        esp_err_t busErr = spi_bus_initialize(spiHost, &busCfg, SPI_DMA_CH_AUTO);
        if (busErr != ESP_OK && busErr != ESP_ERR_INVALID_STATE) {
            return false;
        }

        esp_vfs_fat_sdmmc_mount_config_t mountCfg = {};
        mountCfg.format_if_mount_failed = true;
        mountCfg.max_files = 8;
        mountCfg.allocation_unit_size = 16 * 1024;

        sdmmc_host_t host = SDSPI_HOST_DEFAULT();
        host.slot = spiHost;
        host.max_freq_khz = 4000;

        sdspi_device_config_t slotCfg = SDSPI_DEVICE_CONFIG_DEFAULT();
        slotCfg.gpio_cs = static_cast<gpio_num_t>(pinCs);
        slotCfg.host_id = spiHost;
        slotCfg.gpio_cd = SDSPI_SLOT_NO_CD;

        esp_log_level_set("sdmmc_cmd", ESP_LOG_DEBUG);
        esp_log_level_set("sdspi_host", ESP_LOG_DEBUG);
        esp_err_t err = esp_vfs_fat_sdspi_mount(_mountPath, &host, &slotCfg, &mountCfg, &_card);
        esp_log_level_set("sdmmc_cmd", ESP_LOG_WARN);
        esp_log_level_set("sdspi_host", ESP_LOG_WARN);
        if (err != ESP_OK) {
            ESP_LOGW("SdStorage", "esp_vfs_fat_sdspi_mount(%s) failed: %s (0x%x)", _mountPath, esp_err_to_name(err), err);
            return false;
        }
        sdmmc_card_print_info(stdout, _card);
        return PosixDirectorySdHal::mount(_mountPath);
    }

    void unmount() override {
        if (_card != nullptr) {
            esp_vfs_fat_sdcard_unmount(_mountPath, _card);
            _card = nullptr;
        }
        PosixDirectorySdHal::unmount();
    }
};
static EspIdfFatFsSdHal s_defaultSdHal;
#else
static PosixDirectorySdHal s_defaultSdHal;
#endif

SdStorage::SdStorage(ISdFileSystemHal* hal, ISpiBusLock* spiLock, const char* rootDir)
    : _hal(hal ? hal : &s_defaultSdHal),
      _spiLock(spiLock),
      _initialized(false),
      _committedCount(0),
      _usedBytes(0)
{
    memset(_rootDir, 0, sizeof(_rootDir));
    if (rootDir && rootDir[0] != '\0') {
        strncpy(_rootDir, rootDir, sizeof(_rootDir) - 1);
    } else {
        strncpy(_rootDir, "/sd", sizeof(_rootDir) - 1);
    }
    for (size_t i = 0; i < MAX_RECORDS; ++i) {
        _states[i] = SlotState::FREE;
        _sizes[i] = 0;
    }
}

void SdStorage::formatPath(char* outBuf, size_t maxLen, hal::StorageHandle_t handle, bool isTmp) const {
    snprintf(outBuf, maxLen, "%s/b_%u.%s",
             _rootDir,
             static_cast<unsigned>(handle),
             isTmp ? "tmp" : "bin");
}

bool SdStorage::begin() {
    if (_hal == nullptr) {
        return false;
    }
    SpiBusGuard guard(_spiLock);
    if (!_hal->mount(_rootDir)) {
        return false;
    }
    _committedCount = 0;
    _usedBytes = 0;
    for (size_t i = 0; i < MAX_RECORDS; ++i) {
        char tmpPath[128];
        formatPath(tmpPath, sizeof(tmpPath), static_cast<hal::StorageHandle_t>(i), true);
        _hal->removeFile(tmpPath); // Clean orphan temporary files after crash

        char binPath[128];
        formatPath(binPath, sizeof(binPath), static_cast<hal::StorageHandle_t>(i), false);
        size_t sz = _hal->getFileSize(binPath);
        if (sz > 0) {
            _states[i] = SlotState::COMMITTED;
            _sizes[i] = sz;
            _committedCount++;
            _usedBytes += sz;
        } else {
            _states[i] = SlotState::FREE;
            _sizes[i] = 0;
        }
    }
    _initialized = true;
    return true;
}

void SdStorage::end() {
    if (_initialized && _hal != nullptr) {
        SpiBusGuard guard(_spiLock);
        _hal->unmount();
        _initialized = false;
    }
}

hal::StorageHandle_t SdStorage::beginWrite() {
    if (!_initialized || _hal == nullptr) {
        return GGG_INVALID_HANDLE;
    }
    SpiBusGuard guard(_spiLock);
    for (size_t i = 0; i < MAX_RECORDS; ++i) {
        if (_states[i] == SlotState::FREE) {
            hal::StorageHandle_t h = static_cast<hal::StorageHandle_t>(i);
            char path[128];
            formatPath(path, sizeof(path), h, true);
            if (_hal->createEmptyFile(path)) {
                _states[i] = SlotState::WRITING;
                _sizes[i] = 0;
                return h;
            }
            return GGG_INVALID_HANDLE;
        }
    }
    return GGG_INVALID_HANDLE;
}

size_t SdStorage::writeData(hal::StorageHandle_t handle, const uint8_t* data, size_t len) {
    if (handle >= MAX_RECORDS || _states[handle] != SlotState::WRITING) {
        return 0;
    }
    return writeDataAt(handle, _sizes[handle], data, len);
}

size_t SdStorage::writeDataAt(hal::StorageHandle_t handle, size_t offset, const uint8_t* data, size_t len) {
    if (!_initialized || _hal == nullptr || handle >= MAX_RECORDS ||
        _states[handle] != SlotState::WRITING || !data || len == 0) {
        return 0;
    }
    SpiBusGuard guard(_spiLock);
    char path[128];
    formatPath(path, sizeof(path), handle, true);
    size_t newSize = _sizes[handle];
    size_t written = _hal->writeBytesAt(path, offset, data, len, &newSize);
    if (newSize > _sizes[handle]) {
        _sizes[handle] = newSize;
    }
    return written;
}

bool SdStorage::commitWrite(hal::StorageHandle_t handle) {
    if (!_initialized || _hal == nullptr || handle >= MAX_RECORDS || _states[handle] != SlotState::WRITING) {
        return false;
    }
    SpiBusGuard guard(_spiLock);
    char tmpPath[128];
    char binPath[128];
    formatPath(tmpPath, sizeof(tmpPath), handle, true);
    formatPath(binPath, sizeof(binPath), handle, false);

    if (!_hal->renameFile(tmpPath, binPath)) {
        return false;
    }
    _states[handle] = SlotState::COMMITTED;
    _committedCount++;
    _usedBytes += _sizes[handle];
    return true;
}

void SdStorage::abortWrite(hal::StorageHandle_t handle) {
    if (!_initialized || _hal == nullptr || handle >= MAX_RECORDS || _states[handle] != SlotState::WRITING) {
        return;
    }
    SpiBusGuard guard(_spiLock);
    char tmpPath[128];
    formatPath(tmpPath, sizeof(tmpPath), handle, true);
    _hal->removeFile(tmpPath);
    _states[handle] = SlotState::FREE;
    _sizes[handle] = 0;
}

size_t SdStorage::readData(hal::StorageHandle_t handle, size_t offset, uint8_t* dest, size_t len) {
    if (!_initialized || _hal == nullptr || handle >= MAX_RECORDS ||
        _states[handle] != SlotState::COMMITTED || !dest || len == 0) {
        return 0;
    }
    if (offset >= _sizes[handle]) {
        return 0;
    }
    SpiBusGuard guard(_spiLock);
    char binPath[128];
    formatPath(binPath, sizeof(binPath), handle, false);
    return _hal->readBytesAt(binPath, offset, dest, len);
}

size_t SdStorage::getSize(hal::StorageHandle_t handle) {
    if (handle >= MAX_RECORDS || _states[handle] == SlotState::FREE) {
        return 0;
    }
    return _sizes[handle];
}

bool SdStorage::deleteRecord(hal::StorageHandle_t handle) {
    if (!_initialized || _hal == nullptr || handle >= MAX_RECORDS || _states[handle] == SlotState::FREE) {
        return false;
    }
    SpiBusGuard guard(_spiLock);
    if (_states[handle] == SlotState::WRITING) {
        char tmpPath[128];
        formatPath(tmpPath, sizeof(tmpPath), handle, true);
        _hal->removeFile(tmpPath);
    } else {
        char binPath[128];
        formatPath(binPath, sizeof(binPath), handle, false);
        _hal->removeFile(binPath);
        if (_committedCount > 0) {
            _committedCount--;
        }
        if (_usedBytes >= _sizes[handle]) {
            _usedBytes -= _sizes[handle];
        } else {
            _usedBytes = 0;
        }
    }
    _states[handle] = SlotState::FREE;
    _sizes[handle] = 0;
    return true;
}

} // namespace plugins
} // namespace ggg
