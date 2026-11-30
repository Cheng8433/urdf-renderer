#include "MeshLoader.h"
#include "pathUtils.h"
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/matrix3x3.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

namespace urdf_renderer::io
{
    namespace
    {
        std::string cacheKey(const std::filesystem::path &resolvedPath)
        {
            return resolvedPath.lexically_normal().string();
        }

        void processMesh(const aiMesh *mesh, const aiMatrix4x4 &transform, MeshData &outMeshData)
        {
            const auto vertexOffset = static_cast<unsigned int>(outMeshData.vertices.size());

            // 1. 提取顶点属性
            for (unsigned int i = 0; i < mesh->mNumVertices; ++i)
            {
                MeshVertex vertex{};
                aiVector3D p = transform * mesh->mVertices[i];
                vertex.position = glm::vec3(p.x, p.y, p.z);
                if (mesh->HasNormals())
                {
                    const aiVector3D n = aiMatrix3x3(transform) * mesh->mNormals[i];
                    const glm::vec3 normal(n.x, n.y, n.z);
                    if (glm::length(normal) > 0.0f)
                        vertex.normal = glm::normalize(normal);
                }

                // Assimp 支持多套UV，通常只使用第0套
                if (mesh->HasTextureCoords(0))
                {
                    vertex.uv = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
                }
                else
                {
                    vertex.uv = glm::vec2(0.0f); // 没有UV时填充0
                }

                outMeshData.vertices.push_back(vertex);
            }

            // 2. 提取三角形索引
            for (unsigned int i = 0; i < mesh->mNumFaces; ++i)
            {
                const aiFace &face = mesh->mFaces[i];
                // 确保三角化后每个面都是三角形
                if (face.mNumIndices == 3)
                {
                    outMeshData.indices.push_back(face.mIndices[0] + vertexOffset);
                    outMeshData.indices.push_back(face.mIndices[1] + vertexOffset);
                    outMeshData.indices.push_back(face.mIndices[2] + vertexOffset);
                }
            }
        }

        void processNode(aiNode *node, const aiScene *scene,
                         const aiMatrix4x4 &parentTransform, MeshData &out)
        {
            // 累积变换：父变换 × 本节点局部变换
            aiMatrix4x4 world = parentTransform * node->mTransformation;

            // 处理本节点引用的所有 mesh
            for (unsigned int i = 0; i < node->mNumMeshes; ++i)
            {
                const aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];
                processMesh(mesh, world, out);
            }
            // 递归子节点
            for (unsigned int i = 0; i < node->mNumChildren; ++i)
            {
                processNode(node->mChildren[i], scene, world, out);
            }
        }

    }

    IoResult<std::shared_ptr<const MeshData>> MeshLoader::load(const std::filesystem::path &resolvedPath)
    {
        const std::string key = cacheKey(resolvedPath);
        if (const auto it = cache_.find(key); it != cache_.end())
            return {it->second, IoError::None, {}};

        const std::string display = resolvedPath.string();
        std::error_code ec;
        const bool exists = std::filesystem::exists(resolvedPath, ec);
        if (ec)
        {
            return {std::nullopt, IoError::Unreadable, display + "：" + ec.message()};
        }
        if (!exists)
        {
            return {std::nullopt, IoError::NotFound, display + "：文件不存在"};
        }
        if (!std::filesystem::is_regular_file(resolvedPath, ec))
        {
            return {std::nullopt, IoError::Unreadable, display + "：不是普通文件"};
        }

        // 使用assimp库解析stl/obj/dae文件格式
        Assimp::Importer importer;
        // 保留 DAE 文件自己声明的 up_axis，不让 Collada importer 归一化到 Y-up：
        // URDF 模型与渲染器统一是 Z-up。
        importer.SetPropertyBool(AI_CONFIG_IMPORT_COLLADA_IGNORE_UP_DIRECTION, true);
        // 设置后处理标志，这些是保证数据可用的关键
        const std::string pathStr = utils::pathToUtf8(resolvedPath);
        const aiScene *scene = importer.ReadFile(pathStr.c_str(),
                                                 aiProcess_Triangulate |             // 将多边形三角化，GPU只认三角形
                                                     aiProcess_GenSmoothNormals |    // 若模型缺少法线则自动生成
                                                     aiProcess_JoinIdenticalVertices // 合并相同顶点，优化数据
        );

        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
        {
            return {std::nullopt, IoError::ParseFailed,
                    "Assimp 加载失败：" + std::string(importer.GetErrorString())};
        }

        auto meshData = std::make_shared<MeshData>();
        // 递归遍历场景节点，提取所有网格数据
        // 根节点自身的 mTransformation 由 processNode 乘一次，这里父变换传单位阵。
        processNode(scene->mRootNode, scene, aiMatrix4x4(), *meshData);

        if (meshData->vertices.empty() || meshData->indices.empty())
        {
            return {std::nullopt, IoError::EmptyMesh, "文件中未找到网格数据"};
        }

        cache_[key] = meshData;
        return {meshData, IoError::None, {}};
    }

    std::shared_ptr<const MeshData> MeshLoader::find(const std::filesystem::path &resolvedPath) const
    {
        const auto it = cache_.find(cacheKey(resolvedPath));
        return it != cache_.end() ? it->second : nullptr;
    }

    void MeshLoader::clear()
    {
        cache_.clear();
    }
}
