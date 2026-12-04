#include "ResourceManager.h"
#include "ImageWriter.h"

namespace urdf_renderer::io
{
    IoResult<std::shared_ptr<const MeshData>> ResourceManager::loadMesh(const std::filesystem::path &resolvedPath)
    {
        return meshLoader_.load(resolvedPath);
    }

    IoResult<std::shared_ptr<const ImageData>> ResourceManager::loadImage(const std::filesystem::path &resolvedPath)
    {
        return imageLoader_.load(resolvedPath);
    }

    std::shared_ptr<const MeshData> ResourceManager::findMesh(const std::filesystem::path &resolvedPath) const
    {
        return meshLoader_.find(resolvedPath);
    }

    std::shared_ptr<const ImageData> ResourceManager::findImage(const std::filesystem::path &resolvedPath) const
    {
        return imageLoader_.find(resolvedPath);
    }

    bool ResourceManager::saveImage(const std::filesystem::path &path, int width, int height,
                                    const std::uint8_t *rgba, std::string *error) const
    {
        return savePng(path, width, height, rgba, error);
    }

    void ResourceManager::clear()
    {
        meshLoader_.clear();
        imageLoader_.clear();
    }
}
