#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <random>
#include <atomic>
#include <cstdio>
#include <ctime>

// --- 配置参数 ---
const int NUM_HOSTS = 4;             // 主机数量
const int MAX_RETRANSMISSIONS = 16;  // 最大重传次数
const int SLOT_TIME_MS = 1000;       // 时隙时间 (模拟单位：1秒)
const int PROPAGATION_DELAY_MS = 200;// 传播时延 (模拟单位：0.2秒)

std::mutex cout_mtx; // 专门用于保护 cout 的互斥锁

// --- 共享信道状态 ---
enum class ChannelState { IDLE, BUSY, COLLISION };

struct SharedChannel {
    ChannelState state = ChannelState::IDLE;
    int current_sender_id = -1;

    std::mutex mtx;
    std::condition_variable cv;
};

SharedChannel channel;

// --- 辅助函数：获取当前时间字符串 ---
std::string getCurrentTimeStr() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_time = std::chrono::system_clock::to_time_t(now);
    char buffer[100];
    strftime(buffer, sizeof(buffer), "%H:%M:%S", std::localtime(&now_time));
    return std::string(buffer);
}

// --- 辅助函数：日志打印 ---
void log(const std::string& msg) {
    std::lock_guard<std::mutex> lock(cout_mtx);
    std::cout << "[" << getCurrentTimeStr() << "] " << msg << std::endl;
}

// --- 主机行为模拟 ---
void host_behavior(int host_id) {
    // 每个主机独立的随机数引擎
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> wait_dist(1000, 4000); // 1-4秒等待
    std::uniform_int_distribution<> collision_dist(0, 99); // 冲突概率

    int retransmission_count = 0;

    while (true) {
        // 1. 模拟应用层有数据要发送
        std::this_thread::sleep_for(std::chrono::milliseconds(wait_dist(gen)));

        while (retransmission_count < MAX_RETRANSMISSIONS) {
            bool can_send = false;

            // --- CSMA: 载波监听 ---
            {
                std::unique_lock<std::mutex> lock(channel.mtx);

                // 等待信道空闲
                channel.cv.wait(lock, [] { return channel.state == ChannelState::IDLE; });

                // 模拟传播时延（在锁内，模拟检测到信道空闲的瞬间）
                std::this_thread::sleep_for(std::chrono::milliseconds(PROPAGATION_DELAY_MS));

                // 再次确认信道是否依然空闲（防止在此期间被抢占）
                if (channel.state == ChannelState::IDLE) {
                    // 占用信道
                    channel.state = ChannelState::BUSY;
                    channel.current_sender_id = host_id;
                    can_send = true;

                    char buf[100];
                    sprintf(buf, "[Host %d] 正在发送数据帧...", host_id);
                    log(std::string(buf));
                }
            } // 锁释放

            if (can_send) {
                // --- 模拟发送数据（耗时操作，在锁外进行）---
                // 模拟发送需要的时间
                std::this_thread::sleep_for(std::chrono::milliseconds(SLOT_TIME_MS));

                // 为了演示退避，我们随机制造一个"冲突"场景（概率 20%）
                bool collision_occurred = (collision_dist(gen) < 20); // 20% 概率发生冲突

                if (collision_occurred) {
                    // --- 冲突处理 ---
                    std::this_thread::sleep_for(std::chrono::milliseconds(PROPAGATION_DELAY_MS)); // 检测到冲突的时间

                    {
                        std::lock_guard<std::mutex> lock(channel.mtx);
                        channel.state = ChannelState::IDLE; // 冲突后信道变为空闲
                        channel.current_sender_id = -1;
                        char buf[100];
                        sprintf(buf, "[Host %d] 检测到冲突！(第 %d 次重传，将进行退避)", host_id, retransmission_count + 1);
                        log(std::string(buf));

                        // 通知其他等待的主机
                        channel.cv.notify_all();
                    }

                    // 二进制指数退避算法
                    int k = std::min(retransmission_count, 10);
                    int r = collision_dist(gen) % (1 << k); // 0 到 2^k - 1
                    int wait_time = r * SLOT_TIME_MS;

                    char buf2[100];
                    sprintf(buf2, "[Host %d] 退避 %d 个时隙 (%d ms)", host_id, r, wait_time);
                    log(std::string(buf2));

                    std::this_thread::sleep_for(std::chrono::milliseconds(wait_time));

                    retransmission_count++;
                }
                else {
                    // --- 发送成功 ---
                    {
                        std::lock_guard<std::mutex> lock(channel.mtx);
                        channel.state = ChannelState::IDLE;
                        channel.current_sender_id = -1;
                        char buf[100];
                        sprintf(buf, "[Host %d] 发送成功！", host_id);
                        log(std::string(buf));
                        channel.cv.notify_all(); // 通知其他等待的主机
                    }
                    retransmission_count = 0; // 重置重传计数
                    break; // 跳出重传循环，等待下一次生成数据
                }
            }
            else {
                // 信道忙，等待重试
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }

        if (retransmission_count >= MAX_RETRANSMISSIONS) {
            char buf[100];
            sprintf(buf, "[Host %d] 达到最大重传次数，放弃发送。", host_id);
            log(std::string(buf));
            retransmission_count = 0;
        }
    }
}

int main() {
    log("=== CSMA/CD 模拟开始 ===");
    char buf[100];
    sprintf(buf, "主机数量: %d, 时隙: %dms, 最大重传: %d", NUM_HOSTS, SLOT_TIME_MS, MAX_RETRANSMISSIONS);
    log(std::string(buf));
    log("========================================");

    std::vector<std::thread> hosts;

    for (int i = 0; i < NUM_HOSTS; ++i) {
        hosts.emplace_back(host_behavior, i);
    }

    // 运行一段时间后可以退出（演示运行30秒）
    std::this_thread::sleep_for(std::chrono::seconds(30));

    log("=== 模拟结束 ===");

    // 注意：由于线程是无限循环，这里需要强制退出
    // 实际应用中应该使用信号量或其他机制停止
    for (auto& t : hosts) {
        t.detach(); // 分离线程，让程序可以退出
    }

    return 0;
}