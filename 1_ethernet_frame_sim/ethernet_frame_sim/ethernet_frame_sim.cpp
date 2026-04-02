#include <iostream>
#include <cstdint>
#include <cstring>

// --- 宏定义与类型定义 ---
#define MAC_ADDRESS_LENGTH 6
#define PREAMBLE_LENGTH 7

typedef uint8_t MAC_address[MAC_ADDRESS_LENGTH];

// --- 结构体定义 ---
#pragma pack(push, 1)
struct EthernetFrame {
    uint8_t preamble[PREAMBLE_LENGTH];
    uint8_t sfd;
    MAC_address dest_addr;
    MAC_address src_addr;
    uint16_t type;
    uint8_t payload[1500];
    uint16_t payload_len;
    uint32_t fcs;
};
#pragma pack(pop)

// 本机地址：00:11:22:33:44:55
MAC_address this_mac_address = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55 };

// --- 核心逻辑函数 ---
int mac_address_match(const struct EthernetFrame* frame) {
    if (!frame) return 0;
    const MAC_address& dest = frame->dest_addr;

    // 1. 广播检测 (全 F)
    bool is_broadcast = true;
    for (int i = 0; i < MAC_ADDRESS_LENGTH; i++) {
        if (dest[i] != 0xFF) { is_broadcast = false; break; }
    }
    if (is_broadcast) return 1;

    // 2. 多播检测 (首字节最低位为 1)
    if (dest[0] & 0x01) return 1;

    // 3. 单播匹配 (与本机地址相同)
    if (memcmp(dest, this_mac_address, MAC_ADDRESS_LENGTH) == 0) return 1;

    return 0;
}

// --- 辅助函数：打印 MAC 地址 ---
void print_mac(const char* label, MAC_address mac) {
    printf("%s: %02X:%02X:%02X:%02X:%02X:%02X", label,
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// --- 辅助函数：构建并测试帧 ---
// 传入目的地址，构建一个帧，然后调用 mac_address_match 测试
void test_case(const char* case_name, MAC_address dest_mac) {
    EthernetFrame frame;

    // 初始化帧内存（清零）
    memset(&frame, 0, sizeof(EthernetFrame));

    // 设置目的地址
    memcpy(frame.dest_addr, dest_mac, MAC_ADDRESS_LENGTH);

    // 执行测试
    int result = mac_address_match(&frame);

    // 输出结果
    print_mac(case_name, dest_mac);
    if (result == 1) {
        std::cout << " -> [接收] (网卡接受)" << std::endl;
    }
    else {
        std::cout << " -> [丢弃] (网卡忽略)" << std::endl;
    }
}

// --- 主函数：全场景测试 ---
int main() {
    print_mac("本机物理地址", this_mac_address);
    std::cout << "\n----------------------------------------" << std::endl;
    std::cout << "开始模拟网卡接收过滤测试..." << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    // 1. 单播测试
    // 1.1 目标就是本机 (应该接收)
    MAC_address my_mac = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55 };
    test_case("单播(本机)", my_mac);

    // 1.2 目标是其他主机 (应该丢弃)
    MAC_address other_mac = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF };
    test_case("单播(他人)", other_mac);

    // 2. 广播测试
    // 2.1 广播地址 (应该接收)
    MAC_address broadcast_mac = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    test_case("广播地址", broadcast_mac);

    // 3. 多播测试
    // 3.1 IPv4 多播地址 (首字节 0x01, 末位是 1) (应该接收)
    MAC_address multicast_mac_1 = { 0x01, 0x00, 0x5E, 0x00, 0x00, 0x01 };
    test_case("多播(IPv4)", multicast_mac_1);

    // 3.2 另一个多播地址 (首字节 0x33, 二进制 00110011, 末位是 1) (应该接收)
    MAC_address multicast_mac_2 = { 0x33, 0x33, 0x00, 0x00, 0x00, 0x01 };
    test_case("多播(其他)", multicast_mac_2);

    std::cout << "----------------------------------------" << std::endl;
    std::cout << "测试结束。" << std::endl;

    return 0;
}