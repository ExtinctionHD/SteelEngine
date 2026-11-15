#include "Engine/Scene/Primitive.hpp"

#include "Engine/ConsoleVariable.hpp"
#include "Engine/Render/Vulkan/Pipelines/GraphicsPipeline.hpp"
#include "Engine/Render/Vulkan/Resources/ResourceContext.hpp"

#include "Utils/Assert.hpp"
#include "Utils/Helpers.hpp"

namespace Details
{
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

    static std::vector<glm::vec3> ComputeTangents(
            const std::vector<uint32_t>& indices,
            const std::vector<glm::vec3>& positions,
            const std::vector<glm::vec2>& texCoords)
    {
        Assert(!positions.empty());
        Assert(!texCoords.empty());

        std::vector<glm::vec3> tangents = Repeat(Vector3::kZero, positions.size());

        for (size_t i = 0; i < indices.size(); i = i + 3)
        {
            const glm::vec3& position0 = positions[indices[i]];
            const glm::vec3& position1 = positions[indices[i + 1]];
            const glm::vec3& position2 = positions[indices[i + 2]];

            const glm::vec3 edge1 = position1 - position0;
            const glm::vec3 edge2 = position2 - position0;

            const glm::vec2& texCoord0 = texCoords[indices[i]];
            const glm::vec2& texCoord1 = texCoords[indices[i + 1]];
            const glm::vec2& texCoord2 = texCoords[indices[i + 2]];

            const glm::vec2 deltaTexCoord1 = texCoord1 - texCoord0;
            const glm::vec2 deltaTexCoord2 = texCoord2 - texCoord0;

            float d = deltaTexCoord1.x * deltaTexCoord2.y - deltaTexCoord1.y * deltaTexCoord2.x;

            if (d == 0.0f)
            {
                d = 1.0f;
            }

            const glm::vec3 tangent = (edge1 * deltaTexCoord2.y - edge2 * deltaTexCoord1.y) / d;

            tangents[indices[i]] += tangent;
            tangents[indices[i + 1]] += tangent;
            tangents[indices[i + 2]] += tangent;
        }

        for (auto& tangent : tangents)
        {
            const float lengthSquared = glm::length2(tangent);

            if (lengthSquared > 0.0f)
            {
                tangent *= glm::inversesqrt(lengthSquared);
            }
            else
            {
                tangent.x = 1.0f;
            }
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

    static bool ShouldGenerateBlas()
    {
        static const CVarBool& rayTracingAllowedCVar = CVarBool::Get("r.RayTracingAllowed");

        return rayTracingAllowedCVar.GetValue();
    }
}

const std::vector<VertexInput> Primitive::kVertexInputs{
    VertexInput{ { vk::Format::eR32G32B32Sfloat }, 0, vk::VertexInputRate::eVertex },
    VertexInput{ { vk::Format::eR32G32B32Sfloat }, 0, vk::VertexInputRate::eVertex },
    VertexInput{ { vk::Format::eR32G32B32Sfloat }, 0, vk::VertexInputRate::eVertex },
    VertexInput{ { vk::Format::eR32G32Sfloat }, 0, vk::VertexInputRate::eVertex }
};

Primitive::Primitive(std::vector<uint32_t> indices_,
        std::vector<glm::vec3> positions_, std::vector<glm::vec3> normals_,
        std::vector<glm::vec3> tangents_, std::vector<glm::vec2> texCoords_)
    : indices(std::move(indices_))
    , positions(std::move(positions_))
    , normals(std::move(normals_))
    , tangents(std::move(tangents_))
    , texCoords(std::move(texCoords_))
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
        tangents = Details::ComputeTangents(indices, positions, texCoords);
    }

    sphere = Details::GetBoundingSphereBase(positions);

    for (const auto& pos : positions)
    {
        bbox.Add(pos);
        sphere.Add(pos);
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
