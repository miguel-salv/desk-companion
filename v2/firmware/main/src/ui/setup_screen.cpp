#include "setup_screen.h"
#include "pages.h"

static struct { lv_obj_t *box, *code, *qr = nullptr, *title, *text, *by_hand, *done, *done_text, *close; } screen;
static lv_obj_t *sure;                                // "Erase everything?"
static lv_obj_t *wifi_value, *link_value, *city_value, *pair_value = nullptr;
static constexpr int QR = 198, PAD = 14, TEXT_X = 252;

static bool showing(lv_obj_t *o) { return !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }

static std::string upper(std::string s) {
    for (char &c : s) c = (unsigned char)c < 32 || (unsigned char)c > 126 ? '?' : (char)toupper((unsigned char)c);
    return s;
}
static std::string cut(const std::string &s, size_t most) {
    return s.size() <= most ? s : s.substr(0, most - 2) + "..";
}

void setup_screen_create(Brain &b) {
    screen.box = cover();
    lv_obj_set_style_bg_color(screen.box, COLOR_INK, 0);
    screen.code = box(screen.box, MARGIN, 38, QR + 2 * PAD, QR + 2 * PAD);
    lv_obj_set_style_bg_opa(screen.code, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(screen.code, COLOR_CREAM, 0);
    screen.title = label(screen.box, "", COLOR_GOLD, true);
    lv_obj_set_pos(screen.title, MARGIN, 10);
    screen.text = label(screen.box, "", COLOR_CREAM);
    lv_obj_set_pos(screen.text, TEXT_X, 40);
    lv_obj_set_width(screen.text, SCREEN_W - TEXT_X);
    lv_obj_set_style_text_line_space(screen.text, 5, 0);
    screen.by_hand = label(screen.box, "", COLOR_PINK);
    lv_obj_set_pos(screen.by_hand, MARGIN, 273);
    lv_obj_set_style_text_line_space(screen.by_hand, 5, 0);
    // Once it has joined there is nothing left to scan.
    screen.done = centred(label(screen.box, "CONNECTED", COLOR_GOLD, true), 84);
    screen.done_text = centred(label(screen.box, "", COLOR_CREAM), 128);
    lv_obj_set_style_text_line_space(screen.done_text, 8, 0);
    screen.close = button(screen.box, "Later", 348, 248, 120, TAP, Fill::Bronze, [&b] { b.close_setup(); }, false);

    sure = cover();
    lv_obj_set_style_bg_color(sure, COLOR_INK, 0);
    lv_obj_align(label(sure, "ERASE EVERYTHING?", COLOR_GOLD, true), LV_ALIGN_TOP_MID, 4, 44);
    lv_obj_t *what = label(sure, TWO_CLOCKS ? "THIS FORGETS YOUR WI-FI,\nALARM, SCORES, MESSAGES AND\nTHE LINK TO THE OTHER CLOCK."
                                               : "THIS FORGETS YOUR WI-FI,\nCITY, ALARM AND SCORES.\nIT CAN'T BE UNDONE.", COLOR_CREAM);
    lv_obj_set_style_text_align(what, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(what, 8, 0);
    lv_obj_align(what, LV_ALIGN_TOP_MID, 3, 92);
    button(sure, "Cancel", 40, 200, 192, 76, Fill::Bronze, [] { show(sure, false); });
    button(sure, "Erase", 40 + 192 + BUTTON_GAP, 200, 192, 76, Fill::Red, [&b] { b.erase_everything(); });
}

bool setup_screen_open() { return showing(screen.box) || showing(sure); }

static void draw_code(const std::string &text) {
    if (screen.qr) lv_qrcode_delete(screen.qr);
    screen.qr = lv_qrcode_create(screen.code, QR, COLOR_INK, COLOR_CREAM);
    lv_obj_center(screen.qr);
    if (lv_qrcode_update(screen.qr, text.data(), text.size()) != LV_RES_OK) show(screen.qr, false);
}

void setup_screen_update(Brain &b) {
    if (b.display() == DisplayMode::Night) show(sure, false);
    const Setup &s = b.setup;
    show(screen.box, s.is_open());
    static std::string drawn;
    if (!s.is_open()) {
        if (screen.qr) { lv_qrcode_delete(screen.qr); screen.qr = nullptr; }  // it takes 5 KB
        drawn.clear();
        return;
    }
    const std::string code = s.ready() ? b.setup_scan() : "";
    if (!code.empty() && code != drawn) draw_code(drawn = code);

    const std::string wifi = cut(upper(b.settings().ssid), 13);
    std::string title = "SET UP BY PHONE", text;
    const Setup::Join join = s.join(b);
    // Lines hold 13 letters.
    if (s.failed()) { title = "SETUP FAILED"; text = "THE PAGE\nCOULD NOT\nSTART.\n\nTURN THE\nCLOCK OFF AND\nON AGAIN."; }
    else if (!s.ready()) text = "STARTING...";
    else switch (join) {
        case Setup::Join::Joining:       title = "CONNECTING"; text = "JOINING\n" + wifi + "\n\nYOUR PHONE\nMAY DROP OFF\nFOR A MOMENT."; break;
        case Setup::Join::Joined:        break;  // see below
        case Setup::Join::WrongPassword: title = "WRONG PASSWORD"; text = "THAT ISN'T\nTHE PASSWORD\nFOR\n" + wifi + "\n\nTRY AGAIN ON\nYOUR PHONE."; break;
        case Setup::Join::NotFound:      title = "WI-FI NOT FOUND"; text = "CAN'T FIND\n" + wifi + "\n\nCHECK THE\nNAME ON YOUR\nPHONE."; break;
        case Setup::Join::NoAnswer:      title = "NO ANSWER"; text = wifi + "\nDIDN'T\nANSWER.\n\nMOVE CLOSER,\nOR TRY AGAIN\nON YOUR\nPHONE."; break;
        case Setup::Join::NotTried:
            text = s.phone_here(b.now()) ? "PHONE JOINED.\n\nFILL IN THE\nPAGE ON YOUR\nPHONE."
                                         : "SCAN THIS\nWITH YOUR\nPHONE CAMERA.\n\nIF NO PAGE\nOPENS, GO TO\n" + b.setup_address();
    }
    const bool joined = !s.failed() && s.ready() && join == Setup::Join::Joined;
    show(screen.code, !code.empty() && !joined);
    show(screen.done, joined);
    set_text(screen.done_text, joined ? "THE CLOCK IS NOW ON\n" + cut(upper(b.settings().ssid), 26) + "." : "");
    set_text(screen.title, joined ? "" : title);
    set_text(screen.text, joined ? "" : text);
    // Everything needed to join by hand, if the camera won't do it.
    set_text(screen.by_hand, s.ready() && !joined ? "WI-FI " + upper(s.network()) + "\nPASS  " + s.password() : "");
    static int button_was = -1;
    const int want = joined ? 2 : b.settings().ssid.empty() ? 0 : 1;
    if (button_was != want) {
        button_was = want;
        button_set(screen.close, want == 2 ? "Done" : want ? "Close" : "Later", want == 2 ? Fill::Pink : Fill::Bronze);
    }
}

// ---- The settings page ----

static lv_obj_t *row(lv_obj_t *page, const char *name, int y) {
    lv_obj_set_pos(label(page, name, COLOR_PINK), 40, y);
    lv_obj_t *value = label(page, "", COLOR_CREAM);
    lv_obj_set_pos(value, 136, y);
    return value;
}

void settings_page_create(Brain &b, lv_obj_t *page) {
    if (TWO_CLOCKS) {  // it is the page above Friend
        nav(page, "FRIEND", false);
        corner(label(page, "SETTINGS", COLOR_CREAM, true), false, 0);
    } else {           // it is a room of its own
        picture(page, &cloud_small_sprite, 300, 268);
        picture(page, &cloud_small_sprite, 392, 264);
        room_name(page, LAST_ROOM, "SETTINGS");
    }
    const int y = TWO_CLOCKS ? 48 : 22;
    wifi_value = row(page, "WI-FI", y);
    link_value = row(page, "", y + 24);
    city_value = row(page, "CITY", TWO_CLOCKS ? 92 : 80);
    if (TWO_CLOCKS) pair_value = row(page, "LINKED", 114);
    button(page, "Set up by phone", 40, TWO_CLOCKS ? 140 : 116, 400, 64, Fill::Pink, [&b] { b.open_setup(); });
    button(page, "Erase everything", 40, TWO_CLOCKS ? 220 : 196, 400, TAP, Fill::Bronze, [] { show(sure, true); }, false);
}

void settings_page_update(Brain &b) {
    const Settings &s = b.settings();
    set_text(wifi_value, s.ssid.empty() ? "NOT SET" : cut(upper(s.ssid), 20));
    set_text(link_value, s.ssid.empty() ? "" : b.wifi.online() ? "CONNECTED" : "NOT CONNECTED");
    set_color(link_value, b.wifi.online() ? COLOR_CREAM : COLOR_GOLD);
    std::string city;  // "Chicago,IL,US" with room to breathe
    for (char c : s.city) { city += c; if (c == ',') city += ' '; }
    set_text(city_value, city.empty() ? "NOT SET" : cut(upper(city), 20));
    if (pair_value) set_text(pair_value, b.pal.link.pairing().ready() ? "YES" : "NO");
}

const Page settings_page = {[](Brain &b, lv_obj_t *lower, lv_obj_t *) { settings_page_create(b, lower); }, settings_page_update};
