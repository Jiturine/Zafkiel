#include "cursor.h"
#include "utils.h"
#include <iostream>

static std::string ToString(const CXString &str)
{
    auto cstr = clang_getCString(str);
    std::string res = cstr;
    clang_disposeString(str);
    return res;
}

Cursor::Cursor(const CXCursor &handle) : handle(handle) {}

CXCursorKind Cursor::GetKind() const
{
    return handle.kind;
}

CXSourceLocation Cursor::GetLocation() const
{
    return clang_getCursorLocation(handle);
}

std::string Cursor::GetAnnotateAttr() const
{
    std::string res{};

    auto visitor = [](CXCursor cursor, CXCursor parent, CXClientData data) {
        auto str = static_cast<std::string *>(data);

        if (cursor.kind == CXCursor_AnnotateAttr)
        {
            *str = clang_getCString(clang_getCursorSpelling(cursor));
            return CXChildVisit_Break;
        }

        if (cursor.kind == CXCursor_LastPreprocessing)
            return CXChildVisit_Break;

        return CXChildVisit_Continue;
    };

    clang_visitChildren(handle, visitor, &res);

    return res;
}

std::string Cursor::GetSpelling() const
{
    return ToString(clang_getCursorSpelling(handle));
}

std::vector<Cursor> Cursor::GetChildren() const
{
    std::vector<Cursor> children;

    auto visitor = [](CXCursor cursor, CXCursor parent, CXClientData data) {
        auto container = static_cast<std::vector<Cursor> *>(data);

        container->emplace_back(cursor);

        if (cursor.kind == CXCursor_LastPreprocessing)
            return CXChildVisit_Break;

        return CXChildVisit_Continue;
    };

    clang_visitChildren(handle, visitor, &children);

    return children;
}

CX_CXXAccessSpecifier Cursor::GetAccessSpecifier() const
{
    return clang_getCXXAccessSpecifier(handle);
}

bool Cursor::IsFieldUsingDeclaration() const
{
    if (GetKind() != CXCursor_UsingDeclaration) return false;
    bool field = false;
    clang_visitChildren(handle, [](CXCursor child, CXCursor, CXClientData data) {
        if (clang_getCursorKind(child) == CXCursor_OverloadedDeclRef)
            for (unsigned i = 0; i < clang_getNumOverloadedDecls(child); ++i)
                // GLM 的匿名 union 成员以 IndirectFieldDecl 暴露，libclang 将其归为 UnexposedDecl。
                if (const auto kind = clang_getCursorKind(clang_getOverloadedDecl(child, i));
                    kind == CXCursor_FieldDecl || kind == CXCursor_UnexposedDecl)
                    *static_cast<bool *>(data) = true;
        return CXChildVisit_Continue;
    }, &field);
    return field;
}

std::string Cursor::GetKindName() const
{
    return ToString(clang_getCursorKindSpelling(clang_getCursorKind(handle)));
}
