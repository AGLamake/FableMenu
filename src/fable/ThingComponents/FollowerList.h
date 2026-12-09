#pragma once
#include <vector>

// Walks the game's circular list of followers; a broken list gives nothing
// instead of a crash or a loop that never ends
template <typename Item, typename Node, typename ReadItem>
std::vector<Item> CollectFollowers(Node* head, ReadItem readItem)
{
    std::vector<Item> result;
    if (!head || !head->next)
        return result;
    int steps = 0;
    for (Node* node = head->next; node != head; node = node->next) {
        if (!node || !node->next || ++steps > 4096) {
            result.clear();
            return result;
        }
        if (Item item = readItem(node))
            result.push_back(item);
    }
    return result;
}
