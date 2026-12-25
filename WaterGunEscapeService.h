#pragma once
#include <string>
#include <winsock2.h>
#include <windows.h>
// 40水枪脱离（水带脱困）
#ifdef WATERGUNESCAPESERVICEDLL_EXPORTS
#define WATERGUNESCAPESERVICE_API __declspec(dllexport)
#else
#define WATERGUNESCAPESERVICE_API __declspec(dllimport)
#endif

// 状态回调函数类型定义
// data: 状态帧原始载荷起始(指向0x8D帧头)，length: 整帧长度
typedef void(__stdcall* WaterGunEscapeStateCallback)(uint8_t* data, int length);

extern "C" {
    WATERGUNESCAPESERVICE_API void WaterGunEscapeService_Cleanup();

    // IP设置
    WATERGUNESCAPESERVICE_API void WaterGunEscapeService_SetIp(const char* ip);

    // 连接与断开
    WATERGUNESCAPESERVICE_API bool WaterGunEscapeService_Connection();
    WATERGUNESCAPESERVICE_API void WaterGunEscapeService_DisConnected();
    WATERGUNESCAPESERVICE_API bool WaterGunEscapeService_IsConnected();

    // 水带脱困，operateType: 1开始脱困，0停止脱困(复位)
    WATERGUNESCAPESERVICE_API void WaterGunEscapeService_HoseDetachment(int operateType);
    // 发送心跳包
    WATERGUNESCAPESERVICE_API void WaterGunEscapeService_Heartbeat();

    // 回调注册（0x25状态帧，接收心跳包返回）
    WATERGUNESCAPESERVICE_API void WaterGunEscapeService_RegisterCallback(WaterGunEscapeStateCallback callback);
}