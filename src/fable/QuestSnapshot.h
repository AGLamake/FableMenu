#pragma once
#include <string>
#include <vector>

template <typename Node, typename ReadName>
bool CollectQuestNames(Node* head, ReadName readName, std::vector<std::string>& names)
{
    names.clear();
    if (!head || !head->next)
        return false;
    for (Node* node = head->next; node != head; node = node->next) {
        if (!node || !node->next || names.size() >= 4096) {
            names.clear();
            return false;
        }
        const char* name = readName(node);
        if (!name || !*name) {
            names.clear();
            return false;
        }
        names.emplace_back(name);
    }
    return true;
}
