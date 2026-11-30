#include "ResourceLoader.h"

namespace urdf_renderer::io
{
    IoResult<std::shared_ptr<const MeshData>> ResourceLoader::loadMesh(const std::filesystem::path &resolvedPath)
    {
        return meshLoader_.load(resolvedPath);
    }

    IoResult<std::shared_ptr<const ImageData>> ResourceLoader::loadImage(const std::filesystem::path &resolvedPath)
    {
        return imageLoader_.load(resolvedPath);
    }

    std::shared_ptr<const MeshData> ResourceLoader::findMesh(const std::filesystem::path &resolvedPath) const
    {
        return meshLoader_.find(resolvedPath);
    }

    std::shared_ptr<const ImageData> ResourceLoader::findImage(const std::filesystem::path &resolvedPath) const
    {
        return imageLoader_.find(resolvedPath);
    }

    void ResourceLoader::clear()
    {
        meshLoader_.clear();
        imageLoader_.clear();
    }
}
