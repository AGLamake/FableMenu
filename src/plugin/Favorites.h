#pragma once
#include <algorithm>
#include <string>
#include <vector>

// Entries marked in the lists of the menu, they stand above the others.
// A group is a list of one kind of things, its entries go by internal name

namespace Favorites {

bool Has(const char *group, const std::string &name);
// saved at once
void Toggle(const char *group, const std::string &name);

// moves the favorites to the top, the order stays otherwise
template <typename Row, typename Name> void First(const char *group, std::vector<Row> &rows, Name name) {
  std::stable_partition(rows.begin(), rows.end(), [&](const Row &row) { return Has(group, name(row)); });
}

} // namespace Favorites
