#pragma once
// ============================================================================
//  Capture.h -- 截图（BMP，glReadPixels）与自动巡览截图模式
// ============================================================================
#include <cstdint>
#include <string>

// 读取当前 GL_BACK 缓冲并存成 24 位 BMP
bool saveScreenshotBMP(const std::string& path, int width, int height);

// 按关卡锚点自动巡览并逐点截图，返回成功张数
int runCaptureMode(const std::string& outDir, uint32_t seed, int width, int height,
                   const std::string& shaderDir);