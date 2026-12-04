/**
 * @file SdStorage.h
 * @brief SPI microSD FATFS storage backend implementing ggg::hal::IStorage with SPI bus locking.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_SD_STORAGE_PLUGIN_H
#define GGG_SD_STORAGE_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "ggg/hal/IStorage.h"

#if defined(__has_include)
#if __has_include("autoconf.h")
#include "autoconf.h"
#endif
#endif

#if defined(ESP_PLATFORM) || defined(CONFIG_GGG_RTOS_FREERTOS)
#if __has_include(<freertos/FreeRTOS.h>)
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#define GGG_SD_HAS_FREERTOS_LOCK 1
#endif
#endif

#ifndef CONFIG_GGG_SD_MAX_RECORDS
#define CONFIG_GGG_SD_MAX_RECORDS 64
#endif

#ifndef CONFIG_GGG_SD_MOUNT_POINT
#define CONFIG_GGG_SD_MOUNT_POINT "/sd"
#endif

namespace ggg {
namespace plugins {

/**
 * @brief Cooperative lock interface for serializing access to a shared SPI bus
 *        (e.g., SSD1331 RGB OLED + microSD slot on SG2).
 */
class ISpiBusLock {
public:
    virtual ~ISpiBusLock() = default;
    virtual void lock() = 0;
    virtual void unlock() = 0;
};

class NoOpSpiBusLock : public ISpiBusLock {
public:
    void lock() override {}
    void unlock() override {}
};

class MockSpiBusLock : public ISpiBusLock {
private:
    uint32_t _lockCount;
    uint32_t _unlockCount;
    bool     _currentlyLocked;

public:
    MockSpiBusLock() : _lockCount(0), _unlockCount(0), _currentlyLocked(false) {}

    void lock() override {
        _lockCount++;
        _currentlyLocked = true;
    }

    void unlock() override {
        _unlockCount++;
        _currentlyLocked = false;
    }

    uint32_t getLockCount() const { return _lockCount; }
    uint32_t getUnlockCount() const { return _unlockCount; }
    bool isLocked() const { return _currentlyLocked; }
};

#if defined(GGG_SD_HAS_FREERTOS_LOCK)
class FreeRtosSpiBusLock : public ISpiBusLock {
private:
    StaticSemaphore_t _mutexBuf;
    SemaphoreHandle_t _mutex;

public:
    FreeRtosSpiBusLock() : _mutex(nullptr) {}

    void init() {
        if (_mutex == nullptr) {
            _mutex = xSemaphoreCreateMutexStatic(&_mutexBuf);
        }
    }

    void lock() override {
        if (_mutex != nullptr) {
            xSemaphoreTake(_mutex, portMAX_DELAY);
        }
    }

    void unlock() override {
        if (_mutex != nullptr) {
            xSemaphoreGive(_mutex);
        }
    }
};
#endif

class SpiBusGuard {
private:
    ISpiBusLock* _lock;
public:
    explicit SpiBusGuard(ISpiBusLock* lock) : _lock(lock) {
        if (_lock != nullptr) {
            _lock->lock();
        }
    }
    ~SpiBusGuard() {
        if (_lock != nullptr) {
            _lock->unlock();
        }
    }
};

/**
 * @brief Hardware filesystem HAL backing SdStorage.
 */
class ISdFileSystemHal {
public:
    virtual ~ISdFileSystemHal() = default;
    virtual bool mount(const char* mountPoint) = 0;
    virtual void unmount() = 0;
    virtual bool createEmptyFile(const char* path) = 0;
    virtual size_t writeBytesAt(const char* path, size_t offset, const uint8_t* data, size_t len, size_t* outNewSize) = 0;
    virtual size_t readBytesAt(const char* path, size_t offset, uint8_t* dest, size_t len) = 0;
    virtual size_t getFileSize(const char* path) = 0;
    virtual bool renameFile(const char* oldPath, const char* newPath) = 0;
    virtual bool removeFile(const char* path) = 0;
};

/**
 * @brief Standard C stdio/POSIX file HAL (host directories & mounted ESP-IDF VFS paths).
 */
class PosixDirectorySdHal : public ISdFileSystemHal {
private:
    bool _mounted;

public:
    PosixDirectorySdHal() : _mounted(false) {}

    bool mount(const char* mountPoint) override;
    void unmount() override { _mounted = false; }
    bool isMounted() const { return _mounted; }
    bool createEmptyFile(const char* path) override;
    size_t writeBytesAt(const char* path, size_t offset, const uint8_t* data, size_t len, size_t* outNewSize) override;
    size_t readBytesAt(const char* path, size_t offset, uint8_t* dest, size_t len) override;
    size_t getFileSize(const char* path) override;
    bool renameFile(const char* oldPath, const char* newPath) override;
    bool removeFile(const char* path) override;
};

/**
 * @brief Non-volatile microSD FATFS implementation of ggg::hal::IStorage (Zero-Malloc).
 */
class SdStorage : public ggg::hal::IStorage {
public:
    static constexpr size_t MAX_RECORDS = CONFIG_GGG_SD_MAX_RECORDS;

private:
    enum class SlotState : uint8_t {
        FREE = 0,
        WRITING = 1,
        COMMITTED = 2
    };

    ISdFileSystemHal* _hal;
    ISpiBusLock*      _spiLock;
    char              _rootDir[96];
    bool              _initialized;
    SlotState         _states[MAX_RECORDS];
    size_t            _sizes[MAX_RECORDS];
    size_t            _committedCount;
    size_t            _usedBytes;

    void formatPath(char* outBuf, size_t maxLen, hal::StorageHandle_t handle, bool isTmp) const;

public:
    SdStorage(ISdFileSystemHal* hal = nullptr,
              ISpiBusLock* spiLock = nullptr,
              const char* rootDir = CONFIG_GGG_SD_MOUNT_POINT);

    bool begin();
    void end();

    hal::StorageHandle_t beginWrite() override;
    size_t writeData(hal::StorageHandle_t handle, const uint8_t* data, size_t len) override;
    size_t writeDataAt(hal::StorageHandle_t handle, size_t offset, const uint8_t* data, size_t len) override;
    bool commitWrite(hal::StorageHandle_t handle) override;
    void abortWrite(hal::StorageHandle_t handle) override;

    size_t readData(hal::StorageHandle_t handle, size_t offset, uint8_t* dest, size_t len) override;
    size_t getSize(hal::StorageHandle_t handle) override;
    bool deleteRecord(hal::StorageHandle_t handle) override;

    size_t getCommittedCount() const override { return _committedCount; }
    size_t getUsedBytes() const { return _usedBytes; }
    bool isInitialized() const { return _initialized; }
    const char* getRootDir() const { return _rootDir; }
};

} // namespace plugins
} // namespace ggg

#endif // GGG_SD_STORAGE_PLUGIN_H
