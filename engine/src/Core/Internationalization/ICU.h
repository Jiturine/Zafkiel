#pragma once

#include "unicode/brkiter.h"
#include "unicode/uchriter.h"

namespace Zafkiel
{

enum class BreakIteratorType
{
    Charactor,
    Word,
    Line,
};

class BreakIterator
{
  public:
    virtual void SetString(std::string &&str) = 0;

    virtual int32 MoveToNext() = 0;

    virtual int32 ResetToBeginning() = 0;

};

class ICULineBreakIterator : public BreakIterator
{
  public:
    ICULineBreakIterator(BreakIteratorType type);

    virtual void SetString(std::string &&str) override;

    virtual int32 MoveToNext() override;

    virtual int32 ResetToBeginning() override;

  private:
    std::shared_ptr<icu::BreakIterator> handle;

    uint32 currentPosition;
};

const icu::Locale &GetDefaultLocale();

class ICUTextCharactorIterator : public icu::UCharCharacterIterator
{
  public:
    ICUTextCharactorIterator(std::string &&str)
        : sourceString(MoveTemp(str)),
          icuString(icu::UnicodeString::fromUTF8(sourceString))
    {
        setText(icuString.getTerminatedBuffer(), icuString.length());
        BuildIndexMap();
    }

    int32 InternalIndexToSourceIndex(int32 InInternalIndex) const
    {
        if (InInternalIndex < 0)
            return InInternalIndex;

        if (InInternalIndex >= utf16Utf8Map.size())
            return sourceString.size();

        return utf16Utf8Map[InInternalIndex];
    }

    int32 SourceIndexToInternalIndex(int32 InSourceIndex) const
    {
        if (InSourceIndex <= 0)
            return 0;

        auto it = std::upper_bound(utf16Utf8Map.begin(), utf16Utf8Map.end(), InSourceIndex);
        if (it == utf16Utf8Map.begin())
            return 0;

        return it - utf16Utf8Map.begin() - 1;
    }

    virtual icu::UCharCharacterIterator* clone() const override
    {
        return new ICUTextCharactorIterator(*this);
    }

    void BuildIndexMap()
    {
        utf16Utf8Map.clear();
        utf16Utf8Map.reserve(icuString.length() + 1);

        int32_t length = static_cast<int32_t>(sourceString.size());
        int32_t i = 0;

        while (i < length)
        {
            const int32_t UTF8Offset = i;

            UChar32 CodePoint = 0;
            U8_NEXT(sourceString.data(), i, length, CodePoint);

            if (CodePoint < 0)
                break;

            utf16Utf8Map.push_back(UTF8Offset);

            if (CodePoint > 0xFFFF)
            {
                utf16Utf8Map.push_back(UTF8Offset);
            }
        }

        utf16Utf8Map.push_back(length);
    }

  private:
    std::string sourceString;     // UTF-8
    icu::UnicodeString icuString; // UTF-16
    std::vector<int32> utf16Utf8Map;
};

}
