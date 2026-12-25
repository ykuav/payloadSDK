#include "PaintSprayingService.h"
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
static std::string Ip = "192.168.144.33";
static int Port = 8519;
static bool IsConned = false;

// 协议命令
static uint8_t PAINTSPRAYING_CONTROL = 0x2C; // 双路舵机档位控制，2字节
static uint8_t PAINTSPRAYING_STATUS = 0x25; // 状态反馈接收(2字节)

static std::vector<PaintSprayingStateCallback> paintSprayingStateCallbacks;

void PaintSprayingService_Cleanup() {
    if (client != INVALID_SOCKET) closesocket(client);
    CleanupWinsock();
}

void PaintSprayingService_SetIp(const char* ip) {
    Ip = std::string(ip);
}

static void resetBuffer() {
    recvData.clear();
    recvData.resize(128, 0);
}

static bool parseByte(uint8_t b) {
    switch (parseIndex) {
    case 0:
        if (b != 0x8D) {
            parseIndex = 0;
            resetBuffer();
            return false;
        }
        recvData[0] = b;
        parseIndex++;
        return false;

    case 1:
        recvData[1] = b;
        parseIndex++;
        return false;

    case 2:
        recvData[2] = b;
        parseIndex++;
        return false;

    default: {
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
        while (PaintSprayingService_IsConnected()) {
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
                    for (auto cb : paintSprayingStateCallbacks) {
                        if (recvDataLast[0] != 0x8D) continue;
                        if (recvDataLast[2] == PAINTSPRAYING_STATUS) {
                            // byte0 距离档位, byte1 流量档位 (索引+3)
                            int distanceGear = recvDataLast[3];
                            int flowGear = recvDataLast[4];
                            cb(distanceGear, flowGear);
                        }
                    }
                }
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "油漆喷涂消息接收错误: " << e.what() << std::endl;
        PaintSprayingService_DisConnected();
    }
}

bool PaintSprayingService_Connection() {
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

void PaintSprayingService_DisConnected() {
    if (!IsConned) return;
    closesocket(client);
    client = INVALID_SOCKET;
    IsConned = false;
}

bool PaintSprayingService_IsConnected() {
    return IsConned && client != INVALID_SOCKET;
}

static void SendData(const char* data, int length) {
    if (!PaintSprayingService_IsConnected()) return;
    int result = send(client, data, length, 0);
    if (result == SOCKET_ERROR) {
        int error = WSAGetLastError();
        std::cerr << "油漆喷涂消息发送失败，错误码: " << error << std::endl;
        PaintSprayingService_DisConnected();
    }
}

void PaintSprayingService_GearControl(int distanceGear, int flowGear) {
    if (distanceGear < 0) distanceGear = 0;
    if (distanceGear > 3) distanceGear = 3;
    if (flowGear < 0) flowGear = 0;
    if (flowGear > 3) flowGear = 3;

    Msg msg;
    msg.SetMsgId(PAINTSPRAYING_CONTROL);
    std::vector<uint8_t> payload(2);
    payload[0] = static_cast<uint8_t>(distanceGear);
    payload[1] = static_cast<uint8_t>(flowGear);
    msg.SetPayload(payload);
    SendData(reinterpret_cast<const char*>(msg.GetMsg().data()), msg.length());
}

void PaintSprayingService_RegisterCallback(PaintSprayingStateCallback callback) {
    paintSprayingStateCallbacks.push_back(callback);
}