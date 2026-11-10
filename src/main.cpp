#include "Log.h"

#ifdef _WIN32
#include <windows.h>
#endif

int main() {
#ifdef _WIN32
  // spdlog 在 Windows 下写出的是 UTF-8 字节；控制台默认 936 码页，不切会乱码
  const UINT previous_cp = GetConsoleOutputCP();
  SetConsoleOutputCP(CP_UTF8);
#endif

  urdf_renderer::initLogging();

  spdlog::info("urdf-renderer skeleton");
  spdlog::info("中文日志自检：控制台与 logs/urdf-renderer.log 都应正常显示");

  // 正文



  //

  // 退出前把码页还回去，别让调用方的终端一直停在 65001
  spdlog::default_logger()->flush();
#ifdef _WIN32
  if (previous_cp != 0) {
    SetConsoleOutputCP(previous_cp);
  }
#endif
  return 0;
}
