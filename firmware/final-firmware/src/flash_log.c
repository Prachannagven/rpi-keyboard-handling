#include "flash_log.h"

#include <string.h>

#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/regs/addressmap.h"
#include "pico/flash.h"
#include "pico/time.h"

// Original Raspberry Pi Pico: 2 MiB flash; last 512 KiB belongs to this log.
#define LOG_START_OFFSET FLASH_LOG_START_OFFSET
#define LOG_SIZE_BYTES   0x080000u
#define LOG_PAGE_COUNT   (LOG_SIZE_BYTES / FLASH_PAGE_SIZE)
#define LOG_MAGIC        0x31474F4Cu  // "LOG1" as little-endian bytes
#define LOG_RECORDS_PER_PAGE 30u

_Static_assert(LOG_START_OFFSET + LOG_SIZE_BYTES == PICO_FLASH_SIZE_BYTES,
               "This layout requires the original Pico's 2 MiB flash");
_Static_assert(FLASH_PAGE_SIZE == 256u, "Flash log page format expects 256 bytes");

typedef struct __attribute__((packed)) {
    uint32_t timestamp_ms;
    uint8_t keycode;
    uint8_t modifiers;
    uint8_t kind;
    uint8_t marker;
} flash_record_t;

typedef struct {
    uint32_t magic;
    uint32_t page_number;
    uint32_t count;
    uint32_t checksum;
    flash_record_t records[LOG_RECORDS_PER_PAGE];
} flash_page_t;

_Static_assert(sizeof(flash_page_t) == FLASH_PAGE_SIZE,
               "One flash log page must occupy one program unit");

static flash_page_t staging;
static uint32_t next_page;
static uint32_t last_record_ms;
static bool log_full;

/**
  * @brief  Compute a small integrity checksum over a page's valid records.
  * @param  page: Page to inspect before it is programmed.
  * @retval FNV-1a checksum of page index, count, and valid record bytes.
  */
static uint32_t page_checksum(flash_page_t const *page) {
    uint32_t hash = 2166136261u;
    uint8_t const *data = (uint8_t const *)&page->page_number;
    // Records are not contiguous with page_number/count: hash those separately.
    for (size_t i = 0; i < 2u * sizeof(uint32_t); ++i)
        hash = (hash ^ data[i]) * 16777619u;
    data = (uint8_t const *)page->records;
    for (size_t i = 0; i < page->count * sizeof(flash_record_t); ++i)
        hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

/**
  * @brief  Prepare an empty, erased-image RAM page for later programming.
  * @param  None.
  * @retval None.
  */
static void reset_staging(void) {
    memset(&staging, 0xff, sizeof(staging));
    staging.magic = LOG_MAGIC;
    staging.page_number = next_page;
    staging.count = 0;
}

/**
  * @brief  Find the first fully erased page without changing retained flash.
  * @param  None.
  * @retval None. A completely used region sets log_full.
  */
void flash_log_init(void) {
    next_page = 0;
    while (next_page < LOG_PAGE_COUNT) {
        uint8_t const *page = (uint8_t const *)(XIP_BASE + LOG_START_OFFSET
                                               + next_page * FLASH_PAGE_SIZE);
        bool erased = true;
        for (size_t i = 0; i < FLASH_PAGE_SIZE; ++i) {
            if (page[i] != 0xff) { erased = false; break; }
        }
        if (erased) break;
        ++next_page;
    }
    __atomic_store_n(&log_full, next_page == LOG_PAGE_COUNT, __ATOMIC_RELAXED);
    reset_staging();
}

/**
  * @brief  Program one complete flash page while the other core is locked out.
  * @param  context: Pointer to a flash_page_t in RAM.
  * @retval None.
  * @note   Called by flash_safe_execute(); it never erases flash.
  */
static void program_page(void *context) {
    flash_range_program(LOG_START_OFFSET + next_page * FLASH_PAGE_SIZE,
                        (uint8_t const *)context, FLASH_PAGE_SIZE);
}

/**
  * @brief  Commit the RAM staging page if it contains records.
  * @param  None.
  * @retval None. On a coordination failure, the same page remains staged.
  */
static void flush_page(void) {
    if (!staging.count || log_full) return;
    staging.checksum = page_checksum(&staging);
    int result = flash_safe_execute(program_page, &staging, 100);
    uint8_t const *stored = (uint8_t const *)(XIP_BASE + LOG_START_OFFSET
                                              + next_page * FLASH_PAGE_SIZE);
    if (memcmp(stored, &staging, FLASH_PAGE_SIZE) != 0) {
        // A timeout may happen before or after programming. Retry only when
        // the destination is still erased; never program a damaged page twice.
        if (result != PICO_OK) {
            bool erased = true;
            for (size_t i = 0; i < FLASH_PAGE_SIZE; ++i)
                if (stored[i] != 0xff) { erased = false; break; }
            if (erased) return;
        }
        ++next_page;
        __atomic_store_n(&log_full, next_page == LOG_PAGE_COUNT, __ATOMIC_RELAXED);
        staging.page_number = next_page;
        return;
    }
    ++next_page;
    __atomic_store_n(&log_full, next_page == LOG_PAGE_COUNT, __ATOMIC_RELAXED);
    reset_staging();
}

/**
  * @brief  Stage one event and commit immediately if the page fills.
  * @param  event: Observed event, including milliseconds since Pico boot.
  * @retval None. Full storage or a full staged page after a failed write drops
  *         later events; earlier committed pages remain intact.
  */
void flash_log_record(key_event_t const *event) {
    if (log_full || staging.count == LOG_RECORDS_PER_PAGE) return;
    staging.records[staging.count++] = (flash_record_t){
        .timestamp_ms = event->timestamp_ms,
        .keycode = event->keycode,
        .modifiers = event->modifiers,
        .kind = (uint8_t)event->kind,
        .marker = 0xa5,
    };
    last_record_ms = to_ms_since_boot(get_absolute_time());
    if (staging.count == LOG_RECORDS_PER_PAGE || event->kind == KEY_EVENT_DISCONNECTED)
        flush_page();
}

/**
  * @brief  Persist pending events after one second without new observations.
  * @param  None.
  * @retval None.
  */
void flash_log_flush_if_due(void) {
    if (staging.count == LOG_RECORDS_PER_PAGE ||
        (staging.count && (uint32_t)(to_ms_since_boot(get_absolute_time())
                                     - last_record_ms) >= 1000u))
        flush_page();
}

/**
  * @brief  Read the full flag without transferring log ownership to Core 0.
  * @param  None.
  * @retval true after the final log page is committed.
  */
bool flash_log_is_full(void) {
    return __atomic_load_n(&log_full, __ATOMIC_RELAXED);
}
