#include "Log.h"

int main()
{
    const unsigned int previous_cp = urdf_renderer::enableUtf8Console();
    urdf_renderer::initLogging();

    spdlog::info("urdf-renderer GUI skeleton：启动，渲染待接入");

    spdlog::default_logger()->flush();
    urdf_renderer::restoreConsoleCodePage(previous_cp);
    return 0;
}
