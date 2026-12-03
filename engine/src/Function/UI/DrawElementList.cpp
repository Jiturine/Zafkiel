#include "Function/UI/DrawElementList.h"

namespace Zafkiel
{

void DrawElementList::GenerateBatches()
{
    batches.clear();

    std::stable_sort(elements.begin(), elements.end(), [](const auto &a, const auto &b) {
        return a->layerId < b->layerId;
    });

    // Preserve painter order. Only adjacent elements with identical render state may be batched.
    for (auto &element : elements)
    {
        const bool canAppend = !batches.empty() &&
                               batches.back().layerId == element->layerId &&
                               batches.back().type == element->type &&
                               batches.back().clipStateId == element->clipStateId;

        if (!canAppend)
        {
            batches.push_back({
                .layerId = element->layerId,
                .type = element->type,
                .clipStateId = element->clipStateId,
            });
        }

        batches.back().elements.push_back(MoveTemp(element));
    }
}

} // namespace Zafkiel
