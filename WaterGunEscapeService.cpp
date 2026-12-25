#include "WaterGunEscapeService.h"
#include "common.h"
#include <iostream>
#include <thread>
#include <vector>
#include <mstcpip.h>
#pragma comment(lib, "Ws2_32.lib")

static int parseIndex = 0;
static std::vector<uint8_t> recvData(128);
static std::vector<uint8_t> recvDataLast(128);

// 全局变量
static SOCKET client = INVALID_SOCKET;
static std::string Ip = "192.168.144.31"; // 使用std::string，避免C#传过来的ip后半部分乱码
static int Port = 8519;
static bool IsConned = false;

static uint8_t WATERGUNESCAPE_STATE_SEND = 0x26; // 发送心跳包
static uint8_t WATERGUNESCAPE_STATE_RECEIVE = 0x25; // 接收心跳包(状态)
static uint8_t WATERGUNESCAPE_HOSE_DETACHMENT = 0x2C; // 水带脱困

static std::vector<WaterGunEscapeStateCallback> waterGunEscapeStateCallbacks;

// 清理函数
void WaterGunEscapeService_Cleanup() {
    if (client != INVALID_SOCKET) closesocket(client);
    CleanupWinsock();
}

// 设置IP
void WaterGunEscapeService_SetIp(const char* ip) {
    Ip = std::string(ip);
}

static void resetBuffer() {
    recvData.clear();
    recvData.resize(128, 0);
}

static bool parseByte(uint8_t b) {
    switch (parseIndex) {
    case 0: // Header
        if (b != 0x8D) {
            parseIndex = 0;
            resetBuffer();
            return false;
        }
        recvData[0] = b;
        parseIndex++;
        return false;

    case 1: // LEN
        recvData[1] = b;
        parseIndex++;
        return false;

    case 2: // MSG_ID
        recvData[2] = b;
        parseIndex++;
        return false;

    default: { // payload
        const int expectedLength = static_cast<int>(recvData[1]) + 4;
        if (parseIndex >= static_cast<int>(recvData.size())) {
            recvData.resize(parseIndex + 16);
        }
        recvData[parseIndex] = b;
        parseIndex++;

        if (parseIndex >= expectedLength) {
            recvDataLast.assign(recvData.begin(), recvData.begin() + expectedLength);
            parseIndex = 0;
            resetBuffer();
            return true;
        }
        return false;
    }
    }
}

// 数据接收
static void dataReceive() {
    try {
        while (WaterGunEscapeService_IsConnected()) {
            uint8_t recvBuffer[1024];
            const int bytesReceived = recv(client,
                reinterpret_cast<char*>(recvBuffer), sizeof(recvBuffer), 0);
            if (bytesReceived == SOCKET_ERROR) {
                int error = WSAGetLastError();
                if (error == WSAEWOULDBLOCK) continue;
                throw std::runtime_error("接收失败，错误码: " + std::to_string(error));
            }
            if (bytesReceived == 0) continue;
            // 原样透传：和 Kotlin 的 onMsg(recv) 一致，由上层自己解析
            for (auto cb : waterGunEscapeStateCallbacks) {
                cb(recvBuffer, bytesReceived);
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "40水枪脱离消息接收错误: " << e.what() << std::endl;
        WaterGunEscapeService_DisConnected();
    }
}

// 连接
bool WaterGunEscapeService_Connection() {
    if (IsConned) return true;

    client = connection(Ip, Port);
    if (client == INVALID_SOCKET) {
        IsConned = false;
        return false;
    }

    IsConned = true;
    std::thread t(dataReceive);
    t.detach();
    return true;
}

// 断开连接
void WaterGunEscapeService_DisConnected() {
    if (!IsConned) return;
    closesocket(client);
    client = INVALID_SOCKET;
    IsConned = false;
}

// 检查连接状态
bool WaterGunEscapeService_IsConnected() {
    return IsConned && client != INVALID_SOCKET;
}

// 发送数据
static void SendData(const char* data, int length) {
    if (!WaterGunEscapeService_IsConnected()) return;
    int result = send(client, data, length, 0);
    if (result == SOCKET_ERROR) {
        int error = WSAGetLastError();
        std::cerr << "40水枪脱离消息发送失败，错误码: " << error << std::endl;
        WaterGunEscapeService_DisConnected();
    }
}

// 水带脱困，operateType: 1开始脱困，0停止脱困(复位)
void WaterGunEscapeService_HoseDetachment(int operateType) {
    Msg msg;
    msg.SetMsgId(WATERGUNESCAPE_HOSE_DETACHMENT);
    std::vector<uint8_t> payload(4);
    payload[0] = static_cast<uint8_t>(operateType);
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

// 发送心跳包
void WaterGunEscapeService_Heartbeat() {
    Msg msg;
    msg.SetMsgId(WATERGUNESCAPE_STATE_SEND);
    std::vector<uint8_t> payload(4);
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

// 注册回调函数
void WaterGunEscapeService_RegisterCallback(WaterGunEscapeStateCallback callback) {
    waterGunEscapeStateCallbacks.push_back(callback);
}