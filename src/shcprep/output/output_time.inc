// The time in the .dtb and .dwi headers, which use two bytes per field.
// The request holds "dd-Mmm-yyyy hh:mm:ss", and each offset below picks
// a field from it. The year keeps its last two digits. Only the month
// needs converting.
#define COPY_PAIR(field, start)                                                \
    do {                                                                       \
        (field)[0] = g_cmn_info->timestamp[start];                             \
        (field)[1] = g_cmn_info->timestamp[(start) + 1];                       \
    } while (0)

#define SET_OUTPUT_TIME(header)                                                \
    do {                                                                       \
        COPY_PAIR((header).year, 9);                                           \
        convert_month_name((header).month, g_cmn_info->timestamp + 3);         \
        COPY_PAIR((header).day, 0);                                            \
        COPY_PAIR((header).hour, 12);                                          \
        COPY_PAIR((header).minute, 15);                                        \
        COPY_PAIR((header).second, 18);                                        \
    } while (0)

#define WRITE_OUTPUT_TIME(stream, header)                                      \
    do {                                                                       \
        buf_write((stream), (header).year, 2);                                 \
        buf_write((stream), (header).month, 2);                                \
        buf_write((stream), (header).day, 2);                                  \
        buf_write((stream), (header).hour, 2);                                 \
        buf_write((stream), (header).minute, 2);                               \
        buf_write((stream), (header).second, 2);                               \
    } while (0)
