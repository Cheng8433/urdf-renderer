#include "pathUtils.h"

namespace urdf_renderer::utils
{
    std::string pathToUtf8(const std::filesystem::path &path)
    {
        const std::u8string u8 = path.u8string();
        return std::string(reinterpret_cast<const char *>(u8.data()), u8.size());
    }
}
