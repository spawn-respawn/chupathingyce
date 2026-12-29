/* Blood's c_sources must be package-local. Compile the same standalone
 * reader as port/tools/mcc_cache_report.c and bind its read callback. */
#include "../../port/linux/game/mcc_cache_format.c"

extern int mcc_report_read_file(void *, uint32_t, uint32_t, void *);

int mcc_report_inspect(void *file, uint64_t length,
    struct mcc_cache_report *report, uint64_t report_size) {
    struct mcc_cache_source source = {file, mcc_report_read_file, length};
    if (report_size != sizeof(*report)) return MCC_CACHE_BAD_ARGUMENT;
    return mcc_cache_inspect(&source, report);
}
