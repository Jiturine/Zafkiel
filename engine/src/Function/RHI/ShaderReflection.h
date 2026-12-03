#pragma once

namespace Zafkiel
{
namespace ShaderReflection
{

enum class ResourceTypeCategory
{
    Unknown,
    UniformBlock,
    SampledImage,
    StorageBuffer,
    StorageImage,
};

enum class ResourceAccess
{
    ReadOnly,
    WriteOnly,
    ReadWrite,
};

enum class DataTypeCategory
{
    Unknown,
    Fundamental,
    Struct,
    Array,
};

enum class LayoutRule 
{
    Unknown,
    Std140,
    Std430,
};

enum class SamplerType
{
    Texture2D,
    TextureCube,
};

class DataType
{
  public:
    virtual ~DataType() = default;

    DataType() = default;
    DataType(const std::string &name, DataTypeCategory category) 
        : name(name), category(category) {}

    template <typename T>
        requires std::derived_from<T, DataType>
    const T *As() const { return static_cast<const T *>(this); }

    std::string GetName() const { return name; }
    DataTypeCategory GetCategory() const { return category; }
    
  protected:
    std::string name;
    DataTypeCategory category;
};

class ResourceType
{
  public:
    virtual ~ResourceType() = default;

    ResourceType() = default;
    ResourceType(const std::string &name, ResourceTypeCategory category) 
        : name(name), category(category) {}

    template <typename T>
        requires std::derived_from<T, ResourceType>
    const T *As() const { return static_cast<const T *>(this); }

    std::string GetName() const { return name; }
    ResourceTypeCategory GetCategory() const { return category; }
    
  protected:
    std::string name;
    ResourceTypeCategory category;
};

enum class [[refl]] FundamentalKind
{
    None = 0,
    Float, Float2, Float3, Float4,
    Mat3, Mat4,
    Int, Int2, Int3, Int4,
    UInt, UInt2, UInt3, UInt4,
    Bool
};

class Fundamental final : public DataType
{
  public:
    Fundamental() = default;
    Fundamental(const std::string &name, FundamentalKind kind)
        : DataType(name, DataTypeCategory::Fundamental), kind(kind) {}

    FundamentalKind GetKind() const { return kind; }
    uint32 GetBytes() const;
    uint32 GetBaseTypeCount() const;

  private:
    FundamentalKind kind;
};

inline static std::unordered_map<FundamentalKind, Fundamental> fundamentalTypeDict
{
    {FundamentalKind::Float, {"Float", FundamentalKind::Float}},
    {FundamentalKind::Float2, {"Float2", FundamentalKind::Float2}},
    {FundamentalKind::Float3, {"Float3", FundamentalKind::Float3}},
    {FundamentalKind::Float4, {"Float4", FundamentalKind::Float4}},
    {FundamentalKind::Mat3, {"Mat3", FundamentalKind::Mat3}},
    {FundamentalKind::Mat4, {"Mat4", FundamentalKind::Mat4}},
    {FundamentalKind::Int, {"Int", FundamentalKind::Int}},
    {FundamentalKind::Int2, {"Int2", FundamentalKind::Int2}},
    {FundamentalKind::Int3, {"Int3", FundamentalKind::Int3}},
    {FundamentalKind::Int4, {"Int4", FundamentalKind::Int4}},
    {FundamentalKind::UInt, {"UInt", FundamentalKind::UInt}},
    {FundamentalKind::UInt2, {"UInt2", FundamentalKind::UInt2}},
    {FundamentalKind::UInt3, {"UInt3", FundamentalKind::UInt3}},
    {FundamentalKind::UInt4, {"UInt4", FundamentalKind::UInt4}},
    {FundamentalKind::Bool, {"Bool", FundamentalKind::Bool}},
};

inline const Fundamental *GetFundamentalType(FundamentalKind kind) { return &fundamentalTypeDict.at(kind); }

class Array final : public DataType
{
  public:
    Array(const std::string &name, const DataType *type)
        : DataType(name, DataTypeCategory::Array), elemType(type) {}

    const DataType *GetElemType() const { return elemType; }
    
  private:
    const DataType *elemType;
};


class Field;
class Struct final : public DataType
{ 
  public:
    Struct(const std::string &name) : DataType(name, DataTypeCategory::Struct) {}
    const std::vector<std::shared_ptr<Field>> &GetFields() const { return fields; }
    void AddField(const std::shared_ptr<Field> &field) { fields.push_back(field); }
    
  private:
    std::vector<std::shared_ptr<Field>> fields;
};

class Field
{
  public:
    Field(const std::string &name, const Struct *owner, const DataType *typeInfo)
        : name(name), owner(owner), info(typeInfo) {}

    const DataType *GetTypeInfo() const { return info; }

    const Struct *GetOwner() const { return owner; }

    std::string GetName() const { return name; }

  private:
    const Struct *owner;
    const DataType *info;
    std::string name;
};

class SampledImage final : public ResourceType
{
  public:
    SampledImage() = default;
    SampledImage(const std::string &name, SamplerType type) 
        : ResourceType(name, ResourceTypeCategory::SampledImage), samplerType(type) {}
    SamplerType GetSamplerType() const { return samplerType; }

  private:
    SamplerType samplerType;
};

class StorageBuffer final : public ResourceType
{
  public:
    explicit StorageBuffer(ResourceAccess access)
        : ResourceType("StorageBuffer", ResourceTypeCategory::StorageBuffer), access(access) {}
    ResourceAccess GetAccess() const { return access; }

  private:
    ResourceAccess access;
};

class StorageImage final : public ResourceType
{
  public:
    explicit StorageImage(ResourceAccess access)
        : ResourceType("StorageImage2D", ResourceTypeCategory::StorageImage), access(access) {}
    ResourceAccess GetAccess() const { return access; }

  private:
    ResourceAccess access;
};

inline static std::unordered_map<SamplerType, SampledImage> sampledImageDict
{
    {SamplerType::Texture2D, {"Texture2D", SamplerType::Texture2D}},
    {SamplerType::TextureCube, {"TextureCube", SamplerType::TextureCube}}
};
inline static const SampledImage *GetSampledImageType(SamplerType type) { return &sampledImageDict[type]; }

struct UniformFieldLayout 
{
    uint32 offset = 0;
    uint32 size = 0;

    uint32 elemStride = 0; // 仅 Array 使用 
    uint32 arraySize = 1;
    bool isArray = false;

    uint32 matrixStride = 0; // 矩阵行/列向量之间的字节步长

    std::vector<UniformFieldLayout> children;
};

struct UniformValuePath 
{
    enum PathElemType { Indent, Index };
    struct PathElem 
    {
        PathElemType type;
        std::string name;
        uint32 index;
    };
    std::vector<PathElem> elems;
};

class UniformBlock final : public ResourceType
{ 
  public:
    UniformBlock(const std::string &name, LayoutRule layoutRule, const Struct *structType, UniformFieldLayout layout)
        : ResourceType(name, ResourceTypeCategory::UniformBlock), layoutRule(layoutRule), structType(structType), layout(MoveTemp(layout))
    {
    }

    const Struct *GetType() const { return structType; }

    uint32 GetSize() const { return layout.size; }

    const UniformFieldLayout &GetLayout() const { return layout; }

  private:
    const Struct *structType;

    LayoutRule layoutRule;

    UniformFieldLayout layout;
  
    uint32 hash;
};

}

using ShaderFundamentalType = ShaderReflection::FundamentalKind;

uint32 GetSizeOfShaderFundamentalType(ShaderFundamentalType type);

}
