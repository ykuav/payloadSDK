#pragma once
#include <string>
#include <winsock2.h>
#include <windows.h>
// 电磁网枪
#ifdef EMNETGUNSERVICEDLL_EXPORTS
#define EMNETGUNSERVICE_API __declspec(dllexport)
#else
#define EMNETGUNSERVICE_API __declspec(dllimport)
#endif

// 状态回调函数类型定义
// laserState:     激光状态 0关 1开
// servoAngle:     舵机角度(单位°)
// voltage:        电压(单位V，>400表示可发射)
// netInstalled:   捕捉网安装到位 1到位 0不到位
typedef void(__stdcall* EMNetGunStateCallback)(int laserState, int servoAngle, int voltage, int netInstalled);

extern "C" {
    EMNETGUNSERVICE_API void EMNetGunService_Cleanup();

    // IP设置
    EMNETGUNSERVICE_API void EMNetGunService_SetIp(const char* ip);

    // 连接与断开
    EMNETGUNSERVICE_API bool EMNetGunService_Connection();
    EMNETGUNSERVICE_API void EMNetGunService_DisConnected();
    EMNETGUNSERVICE_API bool EMNetGunService_IsConnected();

    // 发送心跳包
    EMNETGUNSERVICE_API void EMNetGunService_Heartbeat();
    // 发射
    EMNETGUNSERVICE_API void EMNetGunService_Launch();
    // 俯仰控制，pitch 限制 0°~90°
    EMNETGUNSERVICE_API void EMNetGunService_SetPitch(int pitch);
    // 激光控制，isOpen 0关 1开
    EMNETGUNSERVICE_API void EMNetGunService_LaserSwitch(int isOpen);

    // 回调注册（0x25状态反馈，周期300ms自动上报）
    EMNETGUNSERVICE_API void EMNetGunService_RegisterCallback(EMNetGunStateCallback callback);
}