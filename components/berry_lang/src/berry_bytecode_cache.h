#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/stat.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief Build the sibling .bec path for a Berry source path.
     *
     * Replaces a trailing ".be" extension with ".bec". If the path does not end
     * with ".be", appends ".bec" when space allows.
     *
     * @param source_path Virtual/source path.
     * @param out Output buffer.
     * @param out_size Output buffer size.
     * @return true when a .bec path was written, false on invalid input or overflow.
     */
    static inline bool berry_bytecode_cache_path(const char *source_path, char *out, size_t out_size)
    {
        if (source_path == NULL || out == NULL || out_size == 0)
        {
            return false;
        }

        const size_t len = strlen(source_path);
        const char suffix[] = ".be";
        const char bec[] = ".bec";
        const size_t suffix_len = sizeof(suffix) - 1;
        const size_t bec_len = sizeof(bec) - 1;

        if (len >= suffix_len && strcmp(source_path + (len - suffix_len), suffix) == 0)
        {
            const size_t base_len = len - suffix_len;
            if (base_len + bec_len + 1 > out_size)
            {
                return false;
            }
            memcpy(out, source_path, base_len);
            memcpy(out + base_len, bec, bec_len);
            out[base_len + bec_len] = '\0';
            return true;
        }

        if (len + bec_len + 1 > out_size)
        {
            return false;
        }
        memcpy(out, source_path, len);
        memcpy(out + len, bec, bec_len + 1);
        return true;
    }

    /**
     * @brief Decide whether a cached .bec is fresh enough to use.
     *
     * Freshness rule (R15 v1, conservative): use .bec only when both source and
     * .bec exist as regular files and .bec mtime is not older than source mtime.
     * Any missing stat/mtime makes the decision false so source remains authoritative.
     */
    static inline bool berry_bytecode_cache_is_fresh(time_t source_mtime, bool source_ok, time_t bec_mtime, bool bec_ok)
    {
        if (!source_ok || !bec_ok)
        {
            return false;
        }
        return bec_mtime >= source_mtime;
    }

#ifdef __cplusplus
}
#endif