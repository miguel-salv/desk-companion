// When two words count as the same one, and the everyday words Kirby knows.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

enum class Same { No, Exact, Spaces, Plural, Spelling };

std::string tidy_word(const std::string &typed, size_t longest);  // capitals, single spaces, letters only
Same same_word(const std::string &a, const std::string &b);       // the order doesn't matter
bool nearly_same(const std::string &a, const std::string &b);     // a slip of a finger apart: ask

int known_words();
bool knows_word(const std::string &w);
// The known words that best join a and b, best first, leaving out `used`. Both
// clocks get the same list for the same words, whichever way round they are.
std::vector<std::string> words_between(const std::string &a, const std::string &b, const std::vector<std::string> &used, uint32_t seed, size_t count);
uint32_t word_hash(const std::string &w, uint32_t seed = 2166136261u);
