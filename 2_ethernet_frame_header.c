#include <stdint.h>

// 定义 MAC 地址长度为 6 字节
#define MAC_ADDR_LEN 6

// 禁止内存对齐，确保结构体紧凑，总大小为 14 字节
#pragma pack(push, 1)
struct ethernet_frame_header {
    uint8_t dest_addr[MAC_ADDR_LEN];   // 目的地址 (6 字节)
    uint8_t src_addr[MAC_ADDR_LEN];    // 源地址 (6 字节)
    uint16_t type;                     // 类型 (2 字节)
};
#pragma pack(pop)
