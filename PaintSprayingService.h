#pragma once
#include <string>
#include <winsock2.h>
#include <windows.h>
// 油漆喷涂
#ifdef PAINTSPRAYINGSERVICEDLL_EXPORTS
#define PAINTSPRAYINGSERVICE_API __declspec(dllexport)
#else
#define PAINTSPRAYINGSERVICE_API __declspec(dllimport)
#endif

// 状态回调函数类型定义
// distanceGear: 距离档位 0-3
// flowGear:     流量档位 0-3
typedef void(__stdcall* PaintSprayingStateCallback)(int distanceGear, int flowGear);

extern "C" {
    PAINTSPRAYINGSERVICE_API void PaintSprayingService_Cleanup();

    // IP设置
    PAINTSPRAYINGSERVICE_API void PaintSprayingService_SetIp(const char* ip);

    // 连接与断开
    PAINTSPRAYINGSERVICE_API bool PaintSprayingService_Connection();
    PAINTSPRAYINGSERVICE_API void PaintSprayingService_DisConnected();
    PAINTSPRAYINGSERVICE_API bool PaintSprayingService_IsConnected();

    // 双路舵机档位控制，distanceGear 距离档位(0-3)，flowGear 流量档位(0-3)
    PAINTSPRAYINGSERVICE_API void PaintSprayingService_GearControl(int distanceGear, int flowGear);

    // 回调注册（0x25状态反馈，周期300ms自动上报）
    PAINTSPRAYINGSERVICE_API void PaintSprayingService_RegisterCallback(PaintSprayingStateCallback callback);
}