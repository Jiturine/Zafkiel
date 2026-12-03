#include "Core/Internationalization/ICU.h"
#include "unicode/utypes.h"

namespace Zafkiel
{

ICULineBreakIterator::ICULineBreakIterator(BreakIteratorType type)
{
    auto statusCode = U_ZERO_ERROR;
    switch (type)
    {
    case BreakIteratorType::Charactor:
        handle = std::shared_ptr<icu::BreakIterator>(icu::BreakIterator::createCharacterInstance(GetDefaultLocale(), statusCode));
        break;

    case BreakIteratorType::Word:
        handle = std::shared_ptr<icu::BreakIterator>(icu::BreakIterator::createWordInstance(GetDefaultLocale(), statusCode));
        break;

    case BreakIteratorType::Line:
        handle = std::shared_ptr<icu::BreakIterator>(icu::BreakIterator::createLineInstance(GetDefaultLocale(), statusCode));
        break;
    }
}
void ICULineBreakIterator::SetString(std::string &&str)
{
    handle->adoptText(new ICUTextCharactorIterator(MoveTemp(str)));
    ResetToBeginning();
}

int32 ICULineBreakIterator::MoveToNext()
{
    auto breakIt = handle;
	int32 internalIndex = breakIt->next();
    auto &charIt = static_cast<ICUTextCharactorIterator&>(breakIt->getText());

	int32 internalPosition = charIt.SourceIndexToInternalIndex(currentPosition);

	internalPosition = breakIt->following(internalPosition);
	currentPosition = charIt.InternalIndexToSourceIndex(internalPosition);

	return currentPosition;
}

int32 ICULineBreakIterator::ResetToBeginning()
{
    auto breakIt = handle;
    int32 internalBeginIndex = breakIt->first();
    currentPosition = static_cast<ICUTextCharactorIterator&>(breakIt->getText()).InternalIndexToSourceIndex(internalBeginIndex);
    return currentPosition;
}

const icu::Locale &GetDefaultLocale()
{
    auto CreateDefaultLocale = []
    {
        icu::Locale temp("en-US-POSIX");
        if (temp.isBogus())
            temp = icu::Locale();
        return temp;
    };

    static const icu::Locale defaultLocale = CreateDefaultLocale();

    return defaultLocale;
}

}