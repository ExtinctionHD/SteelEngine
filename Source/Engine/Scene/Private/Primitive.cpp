#include "Engine/Scene/Primitive.hpp"

#include "Engine/ConsoleVariable.hpp"
#include "Engine/Render/Vulkan/Pipelines/GraphicsPipeline.hpp"
#include "Engine/Render/Vulkan/Resources/ResourceContext.hpp"

#include "Utils/Assert.hpp"
#include "Utils/Helpers.hpp"

#include <algorithm>
#include <mikktspace.h>

namespace Details
{
    static bool usePreciseSphere = false;
    static CVarBool usePreciseSphereCVar("primitive.UsePreciseSphere", usePreciseSphere);

    static std::vector<glm::vec3> ComputeNormals(
            const std::vector<uint32_t>& indices,
            const std::vector<glm::vec3>& positions)
    {
        Assert(!positions.empty());

        std::vector<glm::vec3> normals = Repeat(Vector3::kZero, positions.size());

        for (size_t i = 0; i < indices.size(); i = i + 3)
        {
            const glm::vec3& position0 = positions[indices[i]];
            const glm::vec3& position1 = positions[indices[i + 1]];
            const glm::vec3& position2 = positions[indices[i + 2]];

            const glm::vec3 edge1 = position1 - position0;
            const glm::vec3 edge2 = position2 - position0;

            const glm::vec3 normal = glm::normalize(glm::cross(edge1, edge2));

            normals[indices[i]] += normal;
            normals[indices[i + 1]] += normal;
            normals[indices[i + 2]] += normal;
        }

        for (auto& normal : normals)
        {
            normal = glm::normalize(normal);
        }

        return normals;
    }

    static std::vector<glm::vec4> ComputeTangents(
            std::vector<uint32_t>& indices,
            std::vector<glm::vec3>& positions,
            std::vector<glm::vec3>& normals,
            std::vector<glm::vec2>& texCoords)
    {
        Assert(!indices.empty() && indices.size() % 3 == 0);
        Assert(positions.size() == normals.size() && positions.size() == texCoords.size());

        struct ContextData
        {
            const std::vector<uint32_t>& indices;
            const std::vector<glm::vec3>& positions;
            const std::vector<glm::vec3>& normals;
            const std::vector<glm::vec2>& texCoords;
            std::vector<glm::vec4> corners;

            uint32_t GetIndex(int face, int vertex) const
            {
                return indices[static_cast<size_t>(face) * 3 + vertex];
            }
        };

        ContextData data{
            indices, positions, normals, texCoords,
            std::vector<glm::vec4>(indices.size())
        };

        SMikkTSpaceInterface interface{};

        interface.m_getNumFaces = [](const SMikkTSpaceContext* context)
            {
                return static_cast<int>(static_cast<ContextData*>(context->m_pUserData)->indices.size() / 3);
            };

        interface.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };

        interface.m_getPosition = [](const SMikkTSpaceContext* context, float out[], int face, int vertex)
            {
                const auto& data = *static_cast<ContextData*>(context->m_pUserData);
                const auto& value = data.positions[data.GetIndex(face, vertex)];
                std::copy_n(&value.x, 3, out);
            };

        interface.m_getNormal = [](const SMikkTSpaceContext* context, float out[], int face, int vertex)
            {
                const auto& data = *static_cast<ContextData*>(context->m_pUserData);
                const auto& value = data.normals[data.GetIndex(face, vertex)];
                std::copy_n(&value.x, 3, out);
            };

        interface.m_getTexCoord = [](const SMikkTSpaceContext* context, float out[], int face, int vertex)
            {
                const auto& data = *static_cast<ContextData*>(context->m_pUserData);
                const auto& value = data.texCoords[data.GetIndex(face, vertex)];
                std::copy_n(&value.x, 2, out);
            };

        interface.m_setTSpaceBasic = [](const SMikkTSpaceContext* context,
                        const float tangent[], float sign, int face, int vertex)
                    {
                        auto& data = *static_cast<ContextData*>(context->m_pUserData);
                        data.corners[static_cast<size_t>(face) * 3 + vertex] =
                                glm::vec4(tangent[0], tangent[1], tangent[2], sign);
                    };

        SMikkTSpaceContext context{ &interface, &data };
        const bool generated = genTangSpaceDefault(&context) != 0;
        Assert(generated);

        // MikkTSpace returns per-corner tangents; split vertices at tangent seams.
        const size_t originalCount = positions.size();
        std::vector<std::vector<uint32_t>> variants(originalCount);
        std::vector<glm::vec4> tangents(originalCount, glm::vec4(1.0f, 0.0f, 0.0f, 1.0f));

        for (size_t corner = 0; corner < indices.size(); ++corner)
        {
            const uint32_t original = indices[corner];
            auto& candidates = variants[original];
            const glm::vec4 tangent = data.corners[corner];

            auto found = std::find_if(candidates.begin(), candidates.end(), [&](uint32_t index)
                {
                    return tangents[index] == tangent;
                });

            if (found != candidates.end())
            {
                indices[corner] = *found;
                continue;
            }

            uint32_t index = original;
            if (!candidates.empty())
            {
                index = static_cast<uint32_t>(positions.size());
                // Copy before push_back, which may reallocate the source vector.
                const glm::vec3 position = positions[original];
                const glm::vec3 normal = normals[original];
                const glm::vec2 texCoord = texCoords[original];
                positions.push_back(position);
                normals.push_back(normal);
                texCoords.push_back(texCoord);
                tangents.push_back(tangent);
            }
            else
            {
                tangents[index] = tangent;
            }

            candidates.push_back(index);
            indices[corner] = index;
        }

        return tangents;
    }

    static glm::vec3 GetFarthestPoint(const glm::vec3& pos,
            const std::vector<glm::vec3>& positions)
    {
        size_t farthestIndex = 0;

        float maxDistanceSquared = glm::length2(positions.front() - pos);

        for (size_t i = 1; i < positions.size(); ++i)
        {
            const float distanceSquared = glm::length2(positions[i] - pos);

            if (distanceSquared > maxDistanceSquared)
            {
                farthestIndex = i;

                maxDistanceSquared = distanceSquared;
            }
        }

        return positions[farthestIndex];
    }

    static Sphere GetBoundingSphereBase(const std::vector<glm::vec3>& positions)
    {
        const glm::vec3& x = positions.front();

        const glm::vec3 y = GetFarthestPoint(x, positions);
        const glm::vec3 z = GetFarthestPoint(y, positions);

        return Sphere{ (y + z) * 0.5f, glm::length(y - z) * 0.5f };
    }

    static Sphere GetBoundingSphereFromBox(const AABBox& bbox)
    {
        return Sphere{ bbox.GetCenter(), glm::length(bbox.GetSize()) * 0.5f };
    }

    static bool ShouldGenerateBlas()
    {
        static const CVarBool& rayTracingAllowedCVar = CVarBool::Get("r.RayTracingAllowed");

        return rayTracingAllowedCVar.GetValue();
    }
}

const std::vector<VertexInput> Primitive::kVertexInputs{
    VertexInput{ { vk::Format::eR32G32B32Sfloat }, 0, vk::VertexInputRate::eVertex },
    VertexInput{ { vk::Format::eR32G32B32Sfloat }, 0, vk::VertexInputRate::eVertex },
    VertexInput{ { vk::Format::eR32G32B32A32Sfloat }, 0, vk::VertexInputRate::eVertex },
    VertexInput{ { vk::Format::eR32G32Sfloat }, 0, vk::VertexInputRate::eVertex }
};

Primitive::Primitive(std::vector<uint32_t> indices_,
        std::vector<glm::vec3> positions_, std::vector<glm::vec3> normals_,
        std::vector<glm::vec4> tangents_, std::vector<glm::vec2> texCoords_, const AABBox& bbox_)
    : indices(std::move(indices_))
    , positions(std::move(positions_))
    , normals(std::move(normals_))
    , tangents(std::move(tangents_))
    , texCoords(std::move(texCoords_))
    , bbox(bbox_)
{
    if (normals.empty())
    {
        normals = Details::ComputeNormals(indices, positions);
    }
    if (texCoords.empty())
    {
        texCoords = Repeat(Vector2::kZero, GetVertexCount());
    }
    if (tangents.empty())
    {
        tangents = Details::ComputeTangents(indices, positions, normals, texCoords);
    }

    if (!bbox.IsValid())
    {
        for (const auto& pos : positions)
        {
            bbox.Add(pos);
        }
    }

    if (Details::usePreciseSphere)
    {
        sphere = Details::GetBoundingSphereBase(positions);

        for (const auto& pos : positions)
        {
            sphere.Add(pos);
        }
    }
    else
    {
        sphere = Details::GetBoundingSphereFromBox(bbox);
    }

    CreateBuffers();

    if (Details::ShouldGenerateBlas())
    {
        GenerateBlas();
    }
}

Primitive::Primitive(const Primitive& other) noexcept
{
    Assert(false);

    DestroyBuffers();
    DestroyBlas();

    indices = other.indices;
    positions = other.positions;
    normals = other.normals;
    tangents = other.tangents;
    texCoords = other.texCoords;

    bbox = other.bbox;
    sphere = other.sphere;

    indexBuffer = other.indexBuffer;
    positionBuffer = other.positionBuffer;
    normalBuffer = other.normalBuffer;
    tangentBuffer = other.tangentBuffer;
    texCoordBuffer = other.texCoordBuffer;

    blas = other.blas;
}

Primitive::Primitive(Primitive&& other) noexcept
{
    std::swap(indices, other.indices);
    std::swap(positions, other.positions);
    std::swap(normals, other.normals);
    std::swap(tangents, other.tangents);
    std::swap(texCoords, other.texCoords);

    std::swap(bbox, other.bbox);
    std::swap(sphere, other.sphere);

    std::swap(indexBuffer, other.indexBuffer);
    std::swap(positionBuffer, other.positionBuffer);
    std::swap(normalBuffer, other.normalBuffer);
    std::swap(tangentBuffer, other.tangentBuffer);
    std::swap(texCoordBuffer, other.texCoordBuffer);

    std::swap(blas, other.blas);
}

Primitive::~Primitive()
{
    DestroyBuffers();
    DestroyBlas();
}

Primitive& Primitive::operator=(Primitive other) noexcept
{
    if (this != &other)
    {
        std::swap(indices, other.indices);
        std::swap(positions, other.positions);
        std::swap(normals, other.normals);
        std::swap(tangents, other.tangents);
        std::swap(texCoords, other.texCoords);

        std::swap(bbox, other.bbox);
        std::swap(sphere, other.sphere);

        std::swap(indexBuffer, other.indexBuffer);
        std::swap(positionBuffer, other.positionBuffer);
        std::swap(normalBuffer, other.normalBuffer);
        std::swap(tangentBuffer, other.tangentBuffer);
        std::swap(texCoordBuffer, other.texCoordBuffer);

        std::swap(blas, other.blas);
    }

    return *this;
}

uint32_t Primitive::GetIndexCount() const
{
    return static_cast<uint32_t>(indices.size());
}

uint32_t Primitive::GetVertexCount() const
{
    return static_cast<uint32_t>(positions.size());
}

void Primitive::CreateBuffers()
{
    const bool blasUsageRequired = Details::ShouldGenerateBlas();

    constexpr vk::BufferUsageFlags blasUsage
            = vk::BufferUsageFlagBits::eShaderDeviceAddress
            | vk::BufferUsageFlagBits::eAccelerationStructureBuildInputReadOnlyKHR;

    constexpr vk::BufferUsageFlags indexUsage
            = vk::BufferUsageFlagBits::eIndexBuffer
            | vk::BufferUsageFlagBits::eStorageBuffer;

    constexpr vk::BufferUsageFlags vertexUsage
            = vk::BufferUsageFlagBits::eVertexBuffer
            | vk::BufferUsageFlagBits::eStorageBuffer;

    Assert(!indices.empty());
    indexBuffer = ResourceContext::CreateBuffer({
        .usage = indexUsage | (blasUsageRequired ? blasUsage : vk::BufferUsageFlags()),
        .initialData = GetByteView(indices)
    });

    Assert(!positions.empty());
    positionBuffer = ResourceContext::CreateBuffer({
        .usage = vertexUsage | (blasUsageRequired ? blasUsage : vk::BufferUsageFlags()),
        .initialData = GetByteView(positions)
    });

    Assert(!normals.empty());
    normalBuffer = ResourceContext::CreateBuffer({
        .usage = vertexUsage,
        .initialData = GetByteView(normals)
    });

    Assert(!tangents.empty());
    tangentBuffer = ResourceContext::CreateBuffer({
        .usage = vertexUsage,
        .initialData = GetByteView(tangents)
    });

    Assert(!texCoords.empty());
    texCoordBuffer = ResourceContext::CreateBuffer({
        .usage = vertexUsage,
        .initialData = GetByteView(texCoords)
    });
}

void Primitive::GenerateBlas()
{
    Assert(!indices.empty());
    Assert(!positions.empty());

    BlasGeometryData geometryData;

    geometryData.indexBuffer = indexBuffer;
    geometryData.indexType = Primitive::kIndexType;
    geometryData.indexCount = static_cast<uint32_t>(indices.size());

    geometryData.vertexBuffer = positionBuffer;
    geometryData.vertexFormat = vk::Format::eR32G32B32Sfloat;
    geometryData.vertexStride = sizeof(glm::vec3);
    geometryData.vertexCount = static_cast<uint32_t>(positions.size());

    blas = ResourceContext::GenerateBlas(geometryData);
}

void Primitive::DestroyBuffers() const
{
    if (indexBuffer)
    {
        ResourceContext::DestroyResourceSafe(indexBuffer);
    }
    if (positionBuffer)
    {
        ResourceContext::DestroyResourceSafe(positionBuffer);
    }
    if (normalBuffer)
    {
        ResourceContext::DestroyResourceSafe(normalBuffer);
    }
    if (tangentBuffer)
    {
        ResourceContext::DestroyResourceSafe(tangentBuffer);
    }
    if (texCoordBuffer)
    {
        ResourceContext::DestroyResourceSafe(texCoordBuffer);
    }
}

void Primitive::DestroyBlas() const
{
    if (blas)
    {
        ResourceContext::DestroyResourceSafe(blas);
    }
}

void Primitive::Draw(vk::CommandBuffer commandBuffer) const
{
    std::vector<vk::Buffer> vertexBuffers;

    if (positionBuffer)
    {
        vertexBuffers.push_back(positionBuffer);
    }
    if (normalBuffer)
    {
        vertexBuffers.push_back(normalBuffer);
    }
    if (tangentBuffer)
    {
        vertexBuffers.push_back(tangentBuffer);
    }
    if (texCoordBuffer)
    {
        vertexBuffers.push_back(texCoordBuffer);
    }

    if (!vertexBuffers.empty())
    {
        const std::vector<vk::DeviceSize> offsets(vertexBuffers.size(), 0);

        commandBuffer.bindVertexBuffers(0, vertexBuffers, offsets);
    }

    if (indexBuffer)
    {
        commandBuffer.bindIndexBuffer(indexBuffer, 0, Primitive::kIndexType);

        commandBuffer.drawIndexed(GetIndexCount(), 1, 0, 0, 0);
    }
    else
    {
        commandBuffer.draw(GetVertexCount(), 1, 0, 0);
    }
}
