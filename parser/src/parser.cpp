#include "parser.h"
#include "cursor.h"
#include <format>
#include <iostream>
#include <string>
#include <fstream>

std::string GetCursorKindName(CXCursorKind kind)
{
    return clang_getCString(clang_getCursorKindSpelling(kind));
}

Attribute ParseAttributes(const Cursor &cursor)
{
    const auto &attr = cursor.GetAnnotateAttr();
    if (!attr.empty())
    {
        if (attr == "reflect" || attr == "refl") return {true, false};
        else if (attr == "noreflect" || attr == "norefl") return {false, true};
        else return {false, false};
    }
    return {false, false};
}

Attribute TransformAttributesByParent(Attribute node_attr, Attribute parent_attr)
{
    if (parent_attr.need_reflect)
    {
        if (node_attr.force_no_reflect) return {false, true};
        else return {true, false};
    }
    else if (parent_attr.force_no_reflect)
    {
        if (node_attr.need_reflect) return {true, false};
        else return {false, true};
    }
    else
    {
        return node_attr;
    }
}

void ParseEnumNode(const Cursor &cursor, EnumNode *node)
{
    for (const auto &child : cursor.GetChildren())
    {
        auto kind = child.GetKind();
        if (kind == CXCursor_EnumConstantDecl)
        {
            auto reflect_attr = ParseAttributes(cursor);
            reflect_attr = TransformAttributesByParent(reflect_attr, node->attr);
            if (reflect_attr.need_reflect)
            {
                node->items.push_back(child.GetSpelling());
            }
        }
    }
}

void Parser::RecurseVisit(const Cursor &cursor, Node *parent)
{
    CXSourceLocation loc = cursor.GetLocation();
    CXFile source = nullptr;
    clang_getExpansionLocation(loc, &source, nullptr, nullptr, nullptr);
    // 使用真实 include 路径后，只生成当前头文件的声明，避免重复反射其包含文件。
    if (source && !clang_File_isEqual(source, parsedFile)) return;
    if (clang_Location_isInSystemHeader(loc))
    {
        return; // 跳过系统头文件
    }
    // PrintCursorInfo(cursor);
    auto kind = cursor.GetKind();
    if (kind == CXCursor_TranslationUnit)
    {
        for (const auto &child : cursor.GetChildren())
        {
            RecurseVisit(child, parent);
        }
    }
    if (kind == CXCursor_Namespace)
    {
        NamespaceNode *node = new NamespaceNode(cursor.GetSpelling());
        for (const auto &child : cursor.GetChildren())
        {
            RecurseVisit(child, node);
        }
        if (node->children.empty())
        {
            delete node;
        }
        else
        {
            parent->children.push_back(node);
        }
    }
    if (kind == CXCursor_ClassDecl || kind == CXCursor_StructDecl)
    {
        auto attr = ParseAttributes(cursor);
        attr = TransformAttributesByParent(attr, parent->attr);
        if (attr.need_reflect)
        {
            ClassNode *node = new ClassNode(cursor.GetSpelling());
            node->attr = attr;
            for (const auto &child : cursor.GetChildren())
            {
                RecurseVisit(child, node);
            }
            parent->children.push_back(node);
        }
    }
    if (kind == CXCursor_EnumDecl)
    {
        auto attr = ParseAttributes(cursor);
        attr = TransformAttributesByParent(attr, parent->attr);
        if (attr.need_reflect)
        {
            EnumNode *node = new EnumNode(cursor.GetSpelling());
            node->attr = attr;
            ParseEnumNode(cursor, node);
            if (node->items.empty())
            {
                delete node;
            }
            else
            {
                parent->children.push_back(node);
            }
        }
    }
    // 由包装类显式公开的基类字段也可反射；不自动展开第三方类型的所有成员。
    if (kind == CXCursor_FieldDecl || cursor.IsFieldUsingDeclaration())
    {
        if (parent->type == Node::Type::Class)
        {
            auto access_specifier = cursor.GetAccessSpecifier();
            if (access_specifier == CX_CXXPrivate || access_specifier == CX_CXXProtected)
            {
                return;
            }
            auto attr = ParseAttributes(cursor);
            attr = TransformAttributesByParent(attr, parent->attr);
            if (attr.need_reflect)
            {
                FieldNode *node = new FieldNode(cursor.GetSpelling());
                node->attr = attr;
                auto current_class = dynamic_cast<ClassNode *>(parent);
                current_class->fields.push_back(node);
            }
        }
    }
}

Node *Parser::ParseFile(const fs::path &filename)
{
    // 模块列表包含所有头文件；没有反射标记的文件无需重复解析整套依赖。
    std::ifstream input(filename);
    if (!input) { std::cerr << "Cannot open reflection input: " << filename << std::endl; return nullptr; }
    const std::string sourceText((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (sourceText.find("[[refl") == std::string::npos && sourceText.find("clang::annotate") == std::string::npos)
        return new Node;
    CXIndex index = clang_createIndex(0, 0);

    // 解析源文件
    // 以虚拟 .cpp 包含目标头文件，避免目标同时被预编译头包含后再次作为主文件解析。
    const auto wrapperName = filename.string() + ".reflection.cpp";
    const auto wrapperSource = "#include \"" + filename.generic_string() + "\"\n";
    CXUnsavedFile wrapper{wrapperName.c_str(), wrapperSource.c_str(), static_cast<unsigned long>(wrapperSource.size())};
    CXTranslationUnit unit = clang_parseTranslationUnit(
        index,
        wrapperName.c_str(),
        extraArgs.data(), extraArgs.size(),
        &wrapper, 1,
        CXTranslationUnit_None);
    if (!unit)
    {
        std::cout << "fail to parse the file!" << std::endl;
        clang_disposeIndex(index);
        return nullptr;
    }
    parsedFile = clang_getFile(unit, filename.generic_string().c_str());
    bool hasErrors = false;
    for (unsigned i = 0; i < clang_getNumDiagnostics(unit); ++i)
    {
        auto diagnostic = clang_getDiagnostic(unit, i);
        if (clang_getDiagnosticSeverity(diagnostic) >= CXDiagnostic_Error)
        {
            hasErrors = true;
            auto message = clang_formatDiagnostic(diagnostic, clang_defaultDiagnosticDisplayOptions());
            std::cerr << clang_getCString(message) << std::endl;
            clang_disposeString(message);
        }
        clang_disposeDiagnostic(diagnostic);
    }
    if (hasErrors)
    {
        clang_disposeTranslationUnit(unit);
        clang_disposeIndex(index);
        return nullptr; // 不再将不完整的 AST 当作成功反射，静默生成空成员列表。
    }
    CXCursor rootCursor = clang_getTranslationUnitCursor(unit);

    // Debug: Print the AST structure
    std::cout << "Parsing file: " << filename << std::endl;

    Node *root = new Node;
    RecurseVisit(rootCursor, root);

    clang_disposeTranslationUnit(unit);
    clang_disposeIndex(index);
    return root;
}
