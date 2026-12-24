#include "setup_screen.h"
#include "pages.h"

static struct { lv_obj_t *box, *code, *qr = nullptr, *title, *text, *close; } screen;
static lv_obj_t *sure;                                // "Erase everything?"
static lv_obj_t *wifi_value, *city_value, *pair_value = nullptr;
static constexpr int QR = 198, PAD = 14, TEXT_X = 250;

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
    screen.code = box(screen.box, MARGIN, 46, QR + 2 * PAD, QR + 2 * PAD);
    lv_obj_set_style_bg_opa(screen.code, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(screen.code, COLOR_CREAM, 0);
    screen.title = label(screen.box, "", COLOR_GOLD);
    lv_obj_set_pos(screen.title, MARGIN, 14);
    screen.text = label(screen.box, "", COLOR_CREAM);
    lv_obj_set_pos(screen.text, TEXT_X, 48);
    lv_obj_set_width(screen.text, SCREEN_W - TEXT_X);
    lv_obj_set_style_text_line_space(screen.text, 5, 0);
    screen.close = button(screen.box, "Later", 348, 268, 120, 42, Fill::Bronze, [&b] { b.close_setup(); }, false);

    sure = cover();
    lv_obj_set_style_bg_color(sure, COLOR_INK, 0);
    lv_obj_align(label(sure, "ERASE EVERYTHING?", COLOR_GOLD, true), LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_t *what = label(sure, TWO_CLOCKS ? "THIS FORGETS YOUR WI-FI,\nALARM, SCORES, MESSAGES AND\nTHE LINK TO THE OTHER CLOCK."
                                               : "THIS FORGETS YOUR WI-FI,\nCITY, ALARM AND SCORES.", COLOR_CREAM);
    lv_obj_set_style_text_align(what, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(what, 8, 0);
    lv_obj_align(what, LV_ALIGN_TOP_MID, 0, 92);
    button(sure, "Keep", 40, 210, 190, 64, Fill::Bronze, [] { show(sure, false); });
    button(sure, "Erase", 250, 210, 190, 64, Fill::Red, [&b] { b.erase_everything(); });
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
    show(screen.code, !code.empty());

    const std::string wifi = cut(upper(b.settings().ssid), 14);
    std::string title = "SET UP BY PHONE", text;
    const Setup::Join join = s.join(b);
    // Lines hold 14 letters.
    if (s.failed()) text = "THE PAGE COULD\nNOT START.\n\nTURN THE CLOCK\nOFF AND ON.";
    else if (!s.ready()) text = "STARTING...";
    else switch (join) {
        case Setup::Join::Joining:       title = "CONNECTING"; text = "JOINING\n" + wifi + "\n\nYOUR PHONE MAY\nDROP OFF FOR\nA MOMENT."; break;
        case Setup::Join::Joined:        title = "CONNECTED"; text = "NOW ON\n" + wifi + "\n\nPRESS CLOSE TO\nFINISH."; break;
        case Setup::Join::WrongPassword: title = "WRONG PASSWORD"; text = "THAT ISN'T THE\nPASSWORD FOR\n" + wifi + "\n\nTRY AGAIN ON\nYOUR PHONE."; break;
        case Setup::Join::NotFound:      title = "WI-FI NOT FOUND"; text = "CAN'T FIND\n" + wifi + "\n\nCHECK THE NAME\nON YOUR PHONE."; break;
        case Setup::Join::NoAnswer:      title = "NO ANSWER"; text = wifi + "\nDIDN'T ANSWER.\n\nMOVE CLOSER OR\nTRY AGAIN ON\nYOUR PHONE."; break;
        case Setup::Join::NotTried:
            text = s.phone_here(b.now()) ? "PHONE JOINED.\n\nFILL IN THE\nPAGE ON YOUR\nPHONE."
                                         : "SCAN THIS WITH\nYOUR PHONE'S\nCAMERA.\n\nIF NO PAGE\nOPENS, GO TO\n" + b.setup_address();
    }
    // Everything needed to join by hand, if the camera won't do it.
    set_text(screen.title, title);
    set_text(screen.text, text);
    static lv_obj_t *by_hand = nullptr;
    if (!by_hand) {
        by_hand = label(screen.box, "", COLOR_PINK);
        lv_obj_set_pos(by_hand, MARGIN, 280);
        lv_obj_set_style_text_line_space(by_hand, 2, 0);
    }
    set_text(by_hand, s.ready() ? upper(s.network()) + "\n" + "PASS " + s.password() : "");
    set_text(lv_obj_get_child(screen.close, 0), b.settings().ssid.empty() ? "Later" : "Close");
}

// ---- The settings page ----

static lv_obj_t *row(lv_obj_t *page, const char *name, int y) {
    lv_obj_set_pos(label(page, name, COLOR_PINK), 40, y);
    lv_obj_t *value = label(page, "", COLOR_CREAM);
    lv_obj_set_pos(value, 160, y);
    return value;
}

void settings_page_create(Brain &b, lv_obj_t *page) {
    if (TWO_CLOCKS) {  // it is the page above Friend
        corner(label(page, "SETTINGS", COLOR_CREAM), false, 0);
        corner(label(page, "v FRIEND", COLOR_PINK), true, 0);
    } else {           // it is a room of its own
        room_name(page, LAST_ROOM, "SETTINGS");
    }
    wifi_value = row(page, "WI-FI", 62);
    city_value = row(page, "CITY", 92);
    if (TWO_CLOCKS) pair_value = row(page, "LINKED", 122);
    button(page, "Set up by phone", 40, TWO_CLOCKS ? 164 : 146, 400, 60, Fill::Pink, [&b] { b.open_setup(); });
    button(page, "Erase everything", 40, TWO_CLOCKS ? 240 : 224, 400, 44, Fill::Bronze, [] { show(sure, true); }, false);
}

void settings_page_update(Brain &b) {
    const Settings &s = b.settings();
    const std::string state = s.ssid.empty() ? "NOT SET" : b.wifi.online() ? cut(upper(s.ssid), 20) : cut(upper(s.ssid), 14) + " (OFF)";
    set_text(wifi_value, state);
    set_text(city_value, s.city.empty() ? "NOT SET" : cut(upper(s.city), 20));
    if (pair_value) set_text(pair_value, b.pal.link.pairing().ready() ? "YES" : "NO");
}

const Page settings_page = {[](Brain &b, lv_obj_t *lower, lv_obj_t *) { settings_page_create(b, lower); }, settings_page_update};
