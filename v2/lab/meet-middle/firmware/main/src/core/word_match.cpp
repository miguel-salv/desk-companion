#include "word_match.h"
#include <algorithm>
#include <cstring>

uint32_t word_hash(const std::string &w, uint32_t h) {
    for (char c : w) h = (h ^ (uint8_t)c) * 16777619u;
    return h ^ h >> 15;
}

std::string tidy_word(const std::string &typed, size_t longest) {
    std::string s;
    for (char c : typed) {
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c == ' ' ? !s.empty() && s.back() != ' ' : c >= 'A' && c <= 'Z') s += c;
    }
    if (s.size() > longest) s.resize(longest);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

static std::string joined(std::string s) {
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    return s;
}

// Many, then one.
static const char *const odd_plurals[][2] = {
    {"MEN", "MAN"}, {"WOMEN", "WOMAN"}, {"CHILDREN", "CHILD"}, {"PEOPLE", "PERSON"}, {"FEET", "FOOT"}, {"TEETH", "TOOTH"},
    {"MICE", "MOUSE"}, {"GEESE", "GOOSE"}, {"LEAVES", "LEAF"}, {"KNIVES", "KNIFE"}, {"WOLVES", "WOLF"}, {"SHELVES", "SHELF"},
    {"LOAVES", "LOAF"}, {"SCARVES", "SCARF"}, {"HALVES", "HALF"}, {"SNOWMEN", "SNOWMAN"}, {"THIEVES", "THIEF"}, {"ELVES", "ELF"}};
// The same word on two sides of an ocean.
static const char *const spellings[][2] = {
    {"COLOUR", "COLOR"}, {"FLAVOUR", "FLAVOR"}, {"FAVOURITE", "FAVORITE"}, {"HARBOUR", "HARBOR"}, {"NEIGHBOUR", "NEIGHBOR"},
    {"HUMOUR", "HUMOR"}, {"GREY", "GRAY"}, {"CENTRE", "CENTER"}, {"THEATRE", "THEATER"}, {"DOUGHNUT", "DONUT"}, {"PYJAMA", "PAJAMA"},
    {"MUM", "MOM"}, {"MUMMY", "MOMMY"}, {"YOGHURT", "YOGURT"}, {"AEROPLANE", "AIRPLANE"}, {"JEWELLERY", "JEWELRY"}, {"COSY", "COZY"},
    {"MOUSTACHE", "MUSTACHE"}, {"TRAVELLER", "TRAVELER"}, {"CHILLI", "CHILI"}, {"WHISKY", "WHISKEY"}, {"OMELETTE", "OMELET"}};

static std::string plain(const std::string &w) {
    for (auto &s : spellings) if (w == s[0]) return s[1];
    return w;
}
static bool ends(const std::string &w, const char *with) {
    const size_t n = strlen(with);
    return w.size() >= n && !w.compare(w.size() - n, n, with);
}

// The word itself, and what it might be the plural of.
static std::vector<std::string> forms(const std::string &w) {
    std::vector<std::string> all = {w};
    for (auto &o : odd_plurals) if (w == o[0]) all.push_back(o[1]);
    if (w.size() >= 4 && ends(w, "S") && !ends(w, "SS") && w != "NEWS" && w != "LENS") {
        all.push_back(w.substr(0, w.size() - 1));
        if (ends(w, "IES")) all.push_back(w.substr(0, w.size() - 3) + "Y");
        for (const char *e : {"SES", "XES", "ZES", "CHES", "SHES", "OES"}) if (ends(w, e)) all.push_back(w.substr(0, w.size() - 2));
    }
    return all;
}

Same same_word(const std::string &a, const std::string &b) {
    if (a.empty() || b.empty()) return Same::No;
    if (a == b) return Same::Exact;
    const std::string x = joined(a), y = joined(b);
    if (x == y) return Same::Spaces;
    if (plain(x) == plain(y)) return Same::Spelling;
    const auto of_x = forms(x), of_y = forms(y);
    for (auto &i : of_x) for (auto &j : of_y) if (i == j) return Same::Plural;
    for (auto &i : of_x) for (auto &j : of_y) if (plain(i) == plain(j)) return Same::Spelling;
    return Same::No;
}

bool nearly_same(const std::string &a, const std::string &b) {
    if (same_word(a, b) != Same::No) return false;
    const std::string x = joined(a), y = joined(b);
    const int n = (int)x.size(), m = (int)y.size(), longer = std::max(n, m);
    if (std::min(n, m) < 4 || std::abs(n - m) > 2) return false;
    // Letters changed, missing, extra, or two swapped.
    std::vector<std::vector<int>> d((size_t)n + 1, std::vector<int>((size_t)m + 1));
    for (int i = 0; i <= n; i++) for (int j = 0; j <= m; j++) {
        if (!i || !j) { d[i][j] = i + j; continue; }
        d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (x[i - 1] != y[j - 1])});
        if (i > 1 && j > 1 && x[i - 1] == y[j - 2] && x[i - 2] == y[j - 1]) d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
    }
    return d[n][m] <= (longer >= 8 ? 2 : 1);
}

// ---- Kirby's words ----

enum : uint32_t {
    SEA = 1u << 0, SKY = 1u << 1, NIGHT = 1u << 2, COLD = 1u << 3, HOT = 1u << 4, WET = 1u << 5, FOOD = 1u << 6, SWEET = 1u << 7,
    DRINK = 1u << 8, HOME = 1u << 9, REST = 1u << 10, PLANT = 1u << 11, BEAST = 1u << 12, SOUND = 1u << 13, PARTY = 1u << 14, LOVE = 1u << 15,
    TRIP = 1u << 16, ROAD = 1u << 17, WORK = 1u << 18, PAPER = 1u << 19, PLAY = 1u << 20, LIGHT = 1u << 21, SOFT = 1u << 22, TREE = 1u << 23,
    LAND = 1u << 24, MORNING = 1u << 25, WEAR = 1u << 26, BODY = 1u << 27, CITY = 1u << 28, SUMMER = 1u << 29, WINTER = 1u << 30, SMALL = 1u << 31};

static const struct { const char *word; uint32_t about; } lexicon[] = {
    {"BEACH", SEA | SUMMER | TRIP | LAND}, {"SAND", SEA | SUMMER | LAND | SMALL}, {"WAVE", SEA | WET | BODY}, {"SHELL", SEA | SMALL | BEAST}, {"BOAT", SEA | TRIP | WET},
    {"ISLAND", SEA | LAND | TRIP | SUMMER}, {"FISH", SEA | BEAST | FOOD | WET}, {"WHALE", SEA | BEAST | WET}, {"HARBOR", SEA | CITY | TRIP}, {"SALT", SEA | FOOD | SMALL},
    {"SWIM", SEA | WET | SUMMER | PLAY}, {"TOWEL", WET | SOFT | SEA | HOME}, {"ANCHOR", SEA | TRIP}, {"CRAB", SEA | BEAST | FOOD}, {"OCEAN", SEA | WET | LAND},
    {"SUN", SKY | HOT | LIGHT | SUMMER | MORNING}, {"MOON", SKY | NIGHT | LIGHT}, {"STAR", SKY | NIGHT | LIGHT | SMALL}, {"CLOUD", SKY | SOFT | WET}, {"RAINBOW", SKY | WET | LIGHT},
    {"BIRD", SKY | BEAST | SOUND | TREE}, {"PLANE", SKY | TRIP}, {"KITE", SKY | PLAY | SUMMER}, {"WIND", SKY | COLD | SOUND}, {"BALLOON", SKY | PARTY | PLAY},
    {"SUNRISE", SKY | MORNING | LIGHT}, {"SUNSET", SKY | NIGHT | LIGHT | LOVE}, {"STORM", SKY | WET | SOUND}, {"FEATHER", SOFT | BEAST | SKY | SMALL}, {"WING", SKY | BEAST | BODY},
    {"DREAM", NIGHT | REST}, {"SLEEP", NIGHT | REST | HOME}, {"BED", NIGHT | REST | HOME | SOFT}, {"PILLOW", REST | SOFT | HOME}, {"BLANKET", REST | SOFT | HOME | WINTER},
    {"LAMP", LIGHT | HOME | NIGHT}, {"CANDLE", LIGHT | NIGHT | PARTY | HOT}, {"SHADOW", NIGHT | LIGHT}, {"OWL", NIGHT | BEAST | TREE}, {"BAT", NIGHT | BEAST | PLAY},
    {"PAJAMAS", NIGHT | WEAR | REST | SOFT}, {"NAP", REST | SMALL | HOME}, {"QUIET", NIGHT | REST | SOUND}, {"STORY", NIGHT | PAPER | REST}, {"LULLABY", NIGHT | SOUND | REST},
    {"SNOW", COLD | WINTER | WET | SKY | SOFT}, {"ICE", COLD | WINTER | WET | DRINK}, {"FROST", COLD | WINTER | MORNING}, {"SNOWMAN", COLD | WINTER | PLAY}, {"SLED", COLD | WINTER | PLAY | TRIP},
    {"MITTENS", COLD | WINTER | WEAR | SOFT}, {"SCARF", COLD | WINTER | WEAR | SOFT}, {"COAT", COLD | WINTER | WEAR}, {"PENGUIN", COLD | BEAST | SEA}, {"SKATES", COLD | WINTER | PLAY | WEAR},
    {"ICE CREAM", COLD | SWEET | FOOD | SUMMER}, {"FRIDGE", COLD | FOOD | HOME}, {"FIRE", HOT | LIGHT | WINTER}, {"OVEN", HOT | FOOD | HOME}, {"SOUP", HOT | FOOD | WET | WINTER},
    {"DESERT", HOT | LAND | TRIP}, {"STEAM", HOT | WET}, {"BATH", HOT | WET | HOME | REST}, {"KETTLE", HOT | DRINK | HOME | MORNING}, {"PEPPER", HOT | FOOD | SMALL},
    {"CAMPFIRE", HOT | NIGHT | TREE | TRIP | LIGHT}, {"VOLCANO", HOT | LAND}, {"RAIN", WET | SKY | SOUND}, {"RIVER", WET | LAND | TRIP}, {"LAKE", WET | LAND | SUMMER},
    {"PUDDLE", WET | SMALL | PLAY | ROAD}, {"UMBRELLA", WET | WEAR | SUMMER}, {"BOOTS", WET | WEAR | WINTER | ROAD}, {"SOAP", WET | HOME | BODY}, {"BUBBLE", WET | PLAY | SMALL},
    {"FROG", WET | BEAST | SMALL | SOUND}, {"DUCK", WET | BEAST | SOUND}, {"FOUNTAIN", WET | CITY}, {"WELL", WET | LAND}, {"BREAD", FOOD | MORNING | HOME},
    {"TOAST", FOOD | MORNING | HOT}, {"BUTTER", FOOD | MORNING | SOFT}, {"JAM", FOOD | SWEET | MORNING}, {"HONEY", FOOD | SWEET | BEAST | LOVE}, {"EGG", FOOD | MORNING | BEAST},
    {"PANCAKE", FOOD | SWEET | MORNING}, {"CHEESE", FOOD | HOME}, {"PIZZA", FOOD | HOT | PARTY | CITY}, {"NOODLES", FOOD | HOT | SOFT}, {"RICE", FOOD | SMALL | PLANT},
    {"PICNIC", FOOD | SUMMER | LAND | LOVE}, {"LUNCH", FOOD | WORK}, {"DINNER", FOOD | NIGHT | HOME | LOVE}, {"BREAKFAST", FOOD | MORNING | HOME}, {"KITCHEN", FOOD | HOME | HOT},
    {"SPOON", FOOD | HOME | SMALL}, {"POTATO", FOOD | PLANT | LAND}, {"CARROT", FOOD | PLANT | WINTER}, {"TOMATO", FOOD | PLANT | SUMMER}, {"MUSHROOM", FOOD | PLANT | TREE | SMALL},
    {"APPLE", FOOD | SWEET | TREE | PLANT}, {"ORANGE", FOOD | SWEET | TREE | MORNING}, {"LEMON", FOOD | TREE | DRINK}, {"BANANA", FOOD | SWEET | MORNING}, {"CHERRY", FOOD | SWEET | TREE | SMALL},
    {"BERRY", FOOD | SWEET | PLANT | SMALL}, {"PEACH", FOOD | SWEET | SUMMER | SOFT}, {"MELON", FOOD | SWEET | SUMMER | WET}, {"CAKE", SWEET | FOOD | PARTY | SOFT}, {"COOKIE", SWEET | FOOD | HOME | SMALL},
    {"CHOCOLATE", SWEET | FOOD | LOVE}, {"CANDY", SWEET | SMALL | PARTY}, {"SUGAR", SWEET | FOOD | SMALL}, {"PIE", SWEET | FOOD | HOT | HOME}, {"DONUT", SWEET | FOOD | MORNING},
    {"COFFEE", DRINK | MORNING | HOT | WORK}, {"TEA", DRINK | HOT | HOME | REST}, {"MILK", DRINK | MORNING | BEAST}, {"JUICE", DRINK | SWEET | MORNING}, {"WATER", DRINK | WET | SEA},
    {"CUP", DRINK | HOME | SMALL}, {"BOTTLE", DRINK | SEA}, {"COCOA", DRINK | HOT | WINTER | SWEET}, {"LEMONADE", DRINK | SUMMER | SWEET}, {"CAFE", DRINK | CITY | FOOD | LOVE},
    {"HOUSE", HOME | CITY}, {"DOOR", HOME | SOUND}, {"WINDOW", HOME | LIGHT | SKY}, {"KEY", HOME | SMALL | SOUND}, {"CHAIR", HOME | REST | TREE}, {"TABLE", HOME | FOOD | TREE},
    {"SOFA", HOME | REST | SOFT}, {"STAIRS", HOME | BODY | CITY}, {"ROOF", HOME | SKY}, {"GARDEN", HOME | PLANT | SUMMER | LAND}, {"MIRROR", HOME | BODY | LIGHT},
    {"CLOCK", HOME | MORNING | SOUND | WORK}, {"FAMILY", HOME | LOVE | PARTY}, {"BASKET", HOME | FOOD | PLANT}, {"CARPET", HOME | SOFT}, {"NEST", HOME | BEAST | TREE | SMALL},
    {"FLOWER", PLANT | LOVE | SUMMER | SMALL}, {"ROSE", PLANT | LOVE}, {"GRASS", PLANT | LAND | SUMMER | SOFT}, {"LEAF", PLANT | TREE | SMALL}, {"SEED", PLANT | SMALL | FOOD},
    {"TREE", TREE | PLANT | LAND}, {"FOREST", TREE | LAND | BEAST | PLANT}, {"WOOD", TREE | WORK | HOT}, {"FARM", LAND | BEAST | FOOD | PLANT | WORK}, {"FIELD", LAND | PLANT | PLAY},
    {"CAT", BEAST | HOME | SOFT | REST}, {"DOG", BEAST | HOME | LOVE | PLAY}, {"RABBIT", BEAST | SOFT | SMALL | LAND}, {"HORSE", BEAST | LAND | TRIP}, {"COW", BEAST | LAND | SOUND | DRINK},
    {"SHEEP", BEAST | SOFT | LAND | REST}, {"BEAR", BEAST | TREE | SOFT}, {"MOUSE", BEAST | SMALL | HOME | WORK}, {"BEE", BEAST | SMALL | SOUND | PLANT}, {"BUTTERFLY", BEAST | SMALL | PLANT | SKY | SUMMER},
    {"FOX", BEAST | TREE}, {"SPIDER", BEAST | SMALL | HOME}, {"TURTLE", BEAST | SEA | WET}, {"ELEPHANT", BEAST | LAND}, {"SNAIL", BEAST | SMALL | PLANT | WET},
    {"SONG", SOUND | LOVE | PARTY}, {"MUSIC", SOUND | PARTY | LOVE}, {"GUITAR", SOUND | TREE | PLAY}, {"PIANO", SOUND | HOME | PLAY}, {"DRUM", SOUND | PARTY | PLAY},
    {"BELL", SOUND | CITY | SMALL}, {"RADIO", SOUND | HOME | ROAD}, {"WHISTLE", SOUND | PLAY | SMALL}, {"WHISPER", SOUND | LOVE | SOFT}, {"DANCE", SOUND | PARTY | LOVE | BODY},
    {"PARTY", PARTY | SOUND | FOOD}, {"GIFT", PARTY | LOVE | PAPER | WINTER}, {"BIRTHDAY", PARTY | SWEET | LOVE}, {"WEDDING", PARTY | LOVE | WEAR}, {"FIREWORKS", PARTY | NIGHT | LIGHT | SOUND | SKY},
    {"KISS", LOVE | BODY | SOFT}, {"HUG", LOVE | BODY | SOFT}, {"HEART", LOVE | BODY}, {"LETTER", LOVE | PAPER | TRIP}, {"RING", LOVE | WEAR | SOUND | SMALL},
    {"FRIEND", LOVE | PLAY | PARTY}, {"SMILE", LOVE | BODY | LIGHT}, {"TRAIN", TRIP | CITY | SOUND}, {"CAR", TRIP | ROAD | CITY}, {"BIKE", TRIP | ROAD | PLAY | SUMMER},
    {"BUS", TRIP | ROAD | CITY | WORK}, {"MAP", TRIP | PAPER | ROAD | LAND}, {"SUITCASE", TRIP | WEAR}, {"TICKET", TRIP | PAPER | PLAY | SMALL}, {"TENT", TRIP | SUMMER | REST | LAND},
    {"HOTEL", TRIP | CITY | REST}, {"HOLIDAY", TRIP | SUMMER | REST | PARTY}, {"BRIDGE", ROAD | CITY | WET}, {"ROAD", ROAD | TRIP | LAND}, {"WALK", ROAD | BODY | LAND},
    {"MOUNTAIN", LAND | TRIP | SKY | COLD}, {"HILL", LAND | PLANT | ROAD}, {"CAVE", LAND | NIGHT | BEAST}, {"ROCK", LAND | SOUND}, {"MUD", LAND | WET | SOFT},
    {"DESK", WORK | PAPER | HOME}, {"OFFICE", WORK | CITY | PAPER}, {"SCHOOL", WORK | PAPER | PLAY | CITY}, {"PHONE", WORK | SOUND | LOVE}, {"MONEY", WORK | PAPER | CITY},
    {"DOCTOR", WORK | BODY}, {"HAMMER", WORK | TREE | SOUND}, {"BOOK", PAPER | REST | HOME | WORK}, {"PENCIL", PAPER | TREE | WORK | SMALL}, {"PAINT", PAPER | PLAY | HOME},
    {"PHOTO", PAPER | LOVE | LIGHT}, {"CARD", PAPER | PLAY | LOVE | PARTY}, {"STAMP", PAPER | SMALL | TRIP}, {"GAME", PLAY | PARTY | HOME}, {"BALL", PLAY | SUMMER | PARTY},
    {"PUZZLE", PLAY | PAPER | HOME}, {"SWING", PLAY | TREE | SUMMER}, {"PARK", PLAY | CITY | TREE | SUMMER}, {"CIRCUS", PLAY | BEAST | PARTY | CITY}, {"MOVIE", PLAY | NIGHT | LOVE | CITY},
    {"HAT", WEAR | SUMMER | WINTER}, {"SHOE", WEAR | ROAD | BODY}, {"SOCK", WEAR | SOFT | BODY | HOME}, {"DRESS", WEAR | PARTY | SUMMER}, {"BUTTON", WEAR | SMALL}, {"POCKET", WEAR | SMALL | WORK},
    {"SWEATER", WEAR | SOFT | WINTER | COLD}, {"GLASSES", WEAR | LIGHT | BODY}, {"HAND", BODY | LOVE | WORK}, {"FOOT", BODY | ROAD}, {"HAIR", BODY | SOFT | WEAR}, {"NOSE", BODY | COLD},
    {"EYE", BODY | LIGHT}, {"TOOTH", BODY | SMALL | SWEET}, {"CITY", CITY | LIGHT | ROAD}, {"MARKET", CITY | FOOD | WORK}, {"TOWER", CITY | SKY}, {"MUSEUM", CITY | PAPER | TRIP},
    {"LIBRARY", CITY | PAPER | REST}, {"SUMMER", SUMMER | HOT | TRIP}, {"WINTER", WINTER | COLD | NIGHT}, {"SPRING", MORNING | PLANT | WET}, {"AUTUMN", TREE | WET | COLD}, {"MORNING", MORNING | LIGHT | SKY},
    {"NIGHT", NIGHT | SKY | REST}, {"LIGHT", LIGHT | SKY | HOME}, {"COTTON", SOFT | PLANT | WEAR}, {"TEDDY", SOFT | BEAST | PLAY | REST}};
static constexpr int WORDS = sizeof lexicon / sizeof lexicon[0];

int known_words() { return WORDS; }

static uint32_t about(const std::string &w) {
    if (w.empty()) return 0;
    for (auto &e : lexicon) if (w == e.word) return e.about;
    for (auto &e : lexicon) if (same_word(w, e.word) != Same::No) return e.about;
    return 0;
}
bool knows_word(const std::string &w) { return about(w) != 0; }

static int bits(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }

std::vector<std::string> words_between(const std::string &a, const std::string &b, const std::vector<std::string> &used, uint32_t seed, size_t count) {
    const uint32_t in_a = about(a), in_b = about(b);
    std::vector<std::pair<uint32_t, int>> all;
    for (int i = 0; i < WORDS; i++) {
        const uint32_t w = lexicon[i].about;
        const int x = bits(w & in_a), y = bits(w & in_b), extra = bits(w & ~(in_a | in_b));
        // Joining both matters most, then how closely, then being about little else.
        const int score = (x && y ? 40 : 0) + 6 * std::min(x, y) + 3 * std::max(x, y) - (in_a | in_b ? extra : 0) + 10;
        all.push_back({(uint32_t)std::max(score, 0) << 20 | (word_hash(lexicon[i].word, seed) & 0xfffff), i});
    }
    std::sort(all.rbegin(), all.rend());
    std::vector<std::string> out;
    for (auto &w : all) {
        if (out.size() == count) break;
        const std::string word = lexicon[w.second].word;
        bool taken = false;
        for (auto &u : used) taken = taken || same_word(u, word) != Same::No;
        if (!taken) out.push_back(word);
    }
    return out;
}
