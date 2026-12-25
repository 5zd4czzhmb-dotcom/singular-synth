// The factory wavetables are written as short recipes: a source, then steps separated by "|".
//   saw | fold .2>.8 | +.4 fm 3 1>4          a>b>c: the value moves from a to c across the table
// The same small language draws the previews of the library.
#pragma once
#include <string>
#include <vector>

namespace singular {

struct TableInfo { const char* name, *category, *recipe; int frames; };
const std::vector<TableInfo>& factoryRecipes();                       // the library, without the sixteen original tables
const std::vector<std::string>& tableCategories();
/** One cycle of n samples (a power of two) at position t of the table, not normalised. False when the recipe cannot be read. */
bool cook (const char* recipe, float t, float* out, int n);

} // namespace singular
