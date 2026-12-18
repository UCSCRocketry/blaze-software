#ifndef SPI_FLASH_H
#define SPI_FLASH_H

#include <Arduino.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <queue>
#include <tuple>
#include <vector>

struct SpiFlashExportCallbacks {
    void* user;
    bool (*onBeginFile)(void* user, const char* filename);
    bool (*onWrite)(void* user, const uint8_t* data, size_t len);
    bool (*onEndFile)(void* user);
};

class W25QXSpiFlash {
 public:
    static constexpr char P_MANDATORY = 0;
    static constexpr char P_URGENT = 1;
    static constexpr char P_IMPORTANT = 2;
    static constexpr char P_STD = 3;
    static constexpr char P_UNIMPORTANT = 4;
    static constexpr char P_OPTIONAL = 5;

    W25QXSpiFlash(const size_t buffer_size = 512, const size_t k_buffer_size = 512);

    ~W25QXSpiFlash();

    bool startUp();

    uint8_t getCS_PIN();

    /** Total raw capacity of the SPI flash chip in bytes. */
    size_t getTotalStorageBytes() const;

    /** Used LittleFS storage in bytes, including filesystem metadata. Returns 0 if unavailable. */
    size_t getUsedStorageBytes() const;

    /** Copy payload into the priority queue; safe for stack buffers. Returns 0 or negative on error. */
    int queue(size_t bytes, const char* data, char priority = P_UNIMPORTANT);

    /** Process one (or one batch of mandatory) queued write(s). */
    ssize_t tick(void);

    /** Append to RAM buffer; spills to flash file when full. Returns 0 or negative on error. */
    int buffer(const size_t bytes, const char* data);

    /** Write buffered data file bytes to flash. Returns 0 or negative on error. */
    int flush(void);

    /** Append to log RAM buffer. */
    ssize_t kLog(const size_t bytes, const char* data);

    /** Write log buffer to flash log file. Returns 0 or negative on error. */
    int kflush(void);

    ssize_t kwrite(const size_t bytes, const char* data);

    ssize_t write(const size_t bytes, const char* data);

    /** Read from the data file at byte offset. */
    ssize_t read(const size_t offset, const size_t bytes, char* buffer);

    /**
     * Walk the LittleFS root (regular files only; no subdirectories). Flushes write buffers first.
     * SPI flash files are not modified or deleted.
     */
    bool exportRootFiles(const SpiFlashExportCallbacks* callbacks);

    /**
     * Same as exportRootFiles, but only files whose names match a glob pattern (* and ?).
     * pattern nullptr or "" exports all files (same as exportRootFiles).
     */
    bool exportRootFilesMatching(const SpiFlashExportCallbacks* callbacks, const char* pattern);

    /**
     * Delete a file on SPI flash by path (e.g. "DATA000.txt"). Uses lfs_remove().
     * Do not remove a path that is the same as the currently open data/log session file.
     */
    bool removeFile(const char* path);

    /** False if path is the active data or log file while that handle is open. */
    bool canRemovePath(const char* path) const;

    /**
     * Delete root regular files matching glob pattern (* and ?). Skips active session files.
     * Returns number removed, or -1 on error (e.g. not mounted, invalid pattern).
     */
    int removeFilesMatching(const char* pattern);

    // Filesystem lifecycle helpers for SPI flash LittleFS volume.
    bool mountfs();
    void unmountfs();
    bool isMounted();

    struct cmp_io_priority {
        bool operator()(const std::tuple<char, std::vector<char>>& l,
                        const std::tuple<char, std::vector<char>>& r) const;
    };

    const size_t buffer_size;
    const size_t k_buffer_size;

 private:
    std::priority_queue<std::tuple<char, std::vector<char>>,
                        std::vector<std::tuple<char, std::vector<char>>>,
                        cmp_io_priority>
        queuedos;

    char* obuff;
    size_t buffer_offset;

    char* kbuff;
    size_t k_buffer_offset;
};

#endif