#include "EMNetGunService.h"
#include "common.h"
#include <iostream>
#include <thread>
#include <vector>
#include <cstring>
#include <mstcpip.h>
#pragma comment(lib, "Ws2_32.lib")

static int parseIndex = 0;
static std::vector<uint8_t> recvData(128);
static std::vector<uint8_t> recvDataLast(128);

// 全局变量
static SOCKET client = INVALID_SOCKET;
static std::string Ip = "192.168.144.33"; // 使用std::string，避免C#传过来的ip后半部分乱码
static int Port = 8519;
static bool IsConned = false;

// 协议命令
static uint8_t EMNETGUN_HEARTBEAT = 0x26; // 心跳包，0字节
static uint8_t EMNETGUN_LAUNCH = 0x2D; // 发射，1字节(空)
static uint8_t EMNETGUN_PITCH = 0x2E; // 俯仰控制，1字节 0~90°
static uint8_t EMNETGUN_LASER = 0x2F; // 激光控制，1字节 00关 01开
static uint8_t EMNETGUN_STATUS = 0x25; // 状态反馈接收(6字节)

static std::vector<EMNetGunStateCallback> emNetGunStateCallbacks;

void EMNetGunService_Cleanup() {
    if (client != INVALID_SOCKET) closesocket(client);
    CleanupWinsock();
}

void EMNetGunService_SetIp(const char* ip) {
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

static void dataReceive() {
    try {
        while (EMNetGunService_IsConnected()) {
            uint8_t recvBuffer[1024];
            const int bytesReceived = recv(client,
                reinterpret_cast<char*>(recvBuffer),
                sizeof(recvBuffer), 0);

            if (bytesReceived == SOCKET_ERROR) {
                const int error = WSAGetLastError();
                if (error == WSAEWOULDBLOCK) continue;
                throw std::runtime_error("接收失败，错误码: " + std::to_string(error));
            }
            if (bytesReceived == 0) continue;

            for (int i = 0; i < bytesReceived; ++i) {
                if (parseByte(recvBuffer[i])) {
                    printHex(recvDataLast);
                    for (auto cb : emNetGunStateCallbacks) {
                        if (recvDataLast[0] != 0x8D) continue;
                        if (recvDataLast[2] == EMNETGUN_STATUS) {
                            // byte1 激光状态, byte2 舵机角度, byte3~4 电压(高位在前), byte5 捕捉网到位
                            int laserState = recvDataLast[3]; // 索引: 0头 1LEN 2ID 3=byte1
                            int servoAngle = recvDataLast[4]; // byte2
                            int voltage = (static_cast<int>(recvDataLast[5]) << 8) | static_cast<int>(recvDataLast[6]); // byte3~4 高位在前
                            int netInstalled = recvDataLast[7]; // byte5
                            cb(laserState, servoAngle, voltage, netInstalled);
                        }
                    }
                }
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "电磁网枪消息接收错误: " << e.what() << std::endl;
        EMNetGunService_DisConnected();
    }
}

bool EMNetGunService_Connection() {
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

void EMNetGunService_DisConnected() {
    if (!IsConned) return;
    closesocket(client);
    client = INVALID_SOCKET;
    IsConned = false;
}

bool EMNetGunService_IsConnected() {
    return IsConned && client != INVALID_SOCKET;
}

static void SendData(const char* data, int length) {
    if (!EMNetGunService_IsConnected()) return;
    int result = send(client, data, length, 0);
    if (result == SOCKET_ERROR) {
        int error = WSAGetLastError();
        std::cerr << "电磁网枪消息发送失败，错误码: " << error << std::endl;
        EMNetGunService_DisConnected();
    }
}

void EMNetGunService_Heartbeat() {
    Msg msg;
    msg.SetMsgId(EMNETGUN_HEARTBEAT);
    std::vector<uint8_t> payload(0);
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

void EMNetGunService_Launch() {
    Msg msg;
    msg.SetMsgId(EMNETGUN_LAUNCH);
    std::vector<uint8_t> payload(1, 0x00); // 1字节(空)
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

void EMNetGunService_SetPitch(int pitch) {
    if (pitch < 0) pitch = 0;
    if (pitch > 90) pitch = 90;
    Msg msg;
    msg.SetMsgId(EMNETGUN_PITCH);
    std::vector<uint8_t> payload(1);
    payload[0] = static_cast<uint8_t>(pitch);
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

void EMNetGunService_LaserSwitch(int isOpen) {
    Msg msg;
    msg.SetMsgId(EMNETGUN_LASER);
    std::vector<uint8_t> payload(1);
    payload[0] = isOpen ? static_cast<uint8_t>(0x01) : static_cast<uint8_t>(0x00);
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

void EMNetGunService_RegisterCallback(EMNetGunStateCallback callback) {
    emNetGunStateCallbacks.push_back(callback);
}