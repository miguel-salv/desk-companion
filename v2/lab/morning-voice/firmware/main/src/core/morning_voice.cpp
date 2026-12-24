#include "morning_voice.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <sstream>
#include "brain.h"
#include "dates.h"

static std::string file(uint32_t number, int part) { return "v" + std::to_string(number) + "-" + std::to_string(part); }

static constexpr uint32_t SUM = 2166136261u;
static uint32_t add_up(uint32_t sum, const std::string &data) {  // FNV-1a
    for (char c : data) sum = (sum ^ (uint8_t)c) * 16777619u;
    return sum;
}

static int local_day(int64_t utc, int *hour = nullptr, int *minute = nullptr) {
    if (!utc) return 0;
    const time_t t = (time_t)utc;
    struct tm l;
    localtime_r(&t, &l);
    if (hour) *hour = l.tm_hour;
    if (minute) *minute = l.tm_min;
    return day_number(l);
}

std::string left_when(int64_t sent, int64_t utc) {
    if (!sent || !utc) return "";
    static const char *const week[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
    int hour = 0, now_hour = 0;
    const int day = local_day(sent, &hour), ago = local_day(utc, &now_hour) - day;
    if (ago < 0) return "";  // one of the clocks was wrong
    if (ago == 0) return hour < 4 ? "LAST NIGHT" : hour < 12 ? "THIS MORNING" : "TODAY";
    if (ago == 1) return hour >= 17 ? "LAST NIGHT" : "YESTERDAY";
    if (ago < 7) return std::string("ON ") + week[weekday_of(day)];
    return "ON " + short_day(sent);
}
std::string short_day(int64_t sent) {
    static const char *const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    if (!sent) return "";
    const time_t t = (time_t)sent;
    struct tm l;
    localtime_r(&t, &l);
    return std::string(months[l.tm_mon]) + " " + std::to_string(l.tm_mday);
}

MorningVoice *morning_voice(Brain &b) { return b.features.off() ? nullptr : (MorningVoice *)b.features.find("mvoice"); }

int MorningVoice::today(Brain &b, int *hour, int *minute) { return local_day(b.utc(), hour, minute); }

// ---- What is saved ----

void MorningVoice::read_state(Platform &p) {
    read_ = true;
    std::istringstream s(Features::load(p, *this, "box"));
    int version = 0;
    if (!(s >> version >> played_ >> up_ >> booked_ >> last_day_ >> moved_ >> damaged_) || version != 1) {
        played_ = up_ = booked_ = last_day_ = 0;
        moved_ = 0;
        damaged_ = false;
        return;
    }
    MorningNote n;
    char state;
    while (box_.size() < 64 && s >> n.number >> n.parts >> state >> n.sent_utc >> n.from_day >> n.sum) {
        if (n.parts < 1 || n.parts > PARTS_MAX) continue;
        n.state = (MorningNote::State)state;
        if (state == 'w' || state == 'h' || state == 'k') box_.push_back(n);
        else trash_.push_back({n.number, n.parts});
    }
}

bool MorningVoice::save(Platform &p) {
    std::ostringstream s;
    s << "1 " << played_ << ' ' << up_ << ' ' << booked_ << ' ' << last_day_ << ' ' << moved_ << ' ' << damaged_ << '\n';
    for (const MorningNote &n : box_)
        s << n.number << ' ' << n.parts << ' ' << (char)n.state << ' ' << n.sent_utc << ' ' << n.from_day << ' ' << n.sum << '\n';
    for (const Trash &t : trash_) s << t.number << ' ' << t.parts << " x 0 0 0\n";  // so a power cut leaves no strays
    return Features::save(p, *this, "box", s.str());
}

void MorningVoice::begin(Platform &p, Brain &b) {
    const bool again = read_;  // after "Try again"
    if (!again) read_state(p);
    b.pal.hold_mornings = true;
    seen_offs_ = b.alarm_offs();
    seen_touches_ = b.touches();
}

void MorningVoice::forget(Platform &p, Brain &b) {
    if (!read_) read_state(p);
    for (const MorningNote &n : box_) trash_.push_back({n.number, n.parts});
    if (moving_) trash_.push_back({moving_, PARTS_MAX});
    for (const Trash &t : trash_) for (int i = 0; i < t.parts; i++) Features::remove(p, *this, file(t.number, i));
    Features::remove(p, *this, "box");
    b.hold_news(false);
    *this = MorningVoice();
    read_ = true;
    seen_offs_ = b.alarm_offs();
    seen_touches_ = b.touches();
}

MorningNote *MorningVoice::find(uint32_t number) {
    for (MorningNote &n : box_) if (n.number == number) return &n;
    return nullptr;
}

// Its files go a part at a time, later.
void MorningVoice::throw_out(uint32_t number) {
    const MorningNote *n = find(number);
    if (!n) return;
    trash_.push_back({n->number, n->parts});
    box_.erase(box_.begin() + (n - box_.data()));
}

void MorningVoice::trash_step(Platform &p) {
    if (trash_.empty()) return;
    Trash &t = trash_.back();
    Features::remove(p, *this, file(t.number, --t.parts));
    if (t.parts <= 0) trash_.pop_back();
}

// ---- Leaving one ----

// Their clock doesn't say when one was played, because that would tell us when
// they got up. So this only counts mornings on our own calendar.
int MorningVoice::ahead(Brain &b) const {
    const int day = b.utc() ? today(b) : last_day_;
    return std::clamp(booked_ - day, 0, AHEAD_MAX);
}

std::string MorningVoice::send(Platform &p, Brain &b, const std::string &packed) {
    const int filled = ahead(b), day = b.utc() ? today(b) : last_day_;
    if (filled >= AHEAD_MAX) return "5 MORNINGS ARE FULL ALREADY";
    if (!b.send_voice(packed, true)) return b.pal.delivery(b.now());
    booked_ = day + filled + 1;
    last_day_ = day;
    changed(p);
    return "";
}

// ---- Out of the inbox, into the box ----

void MorningVoice::move_step(Platform &p, Brain &b, int64_t now) {
    Friend &pal = b.pal;
    const auto &in = pal.link.inbox();
    const uint32_t reading = pal.reading() ? pal.reading()->number : 0;  // it was let through as an ordinary one
    const Message *first = nullptr;
    size_t at = 0;
    int here = 0;
    for (size_t i = 0; i < in.size(); i++) {
        if (!in[i].morning() || !pal.whole_voice(i)) continue;
        if (!here++) {
            first = &in[i];
            at = i;
        }
    }
    const bool full = std::count_if(box_.begin(), box_.end(), [](const MorningNote &n) { return n.state == MorningNote::Waiting; }) >= BOX_MAX;
    pal.hold_mornings = here <= STUCK_MAX || (!full && now >= move_again_at_);  // or they would block everything behind them
    if (!first || first->number == reading) return;  // strictly in order

    const uint32_t number = first->number;
    const int parts = first->parts();
    const auto take_out = [&] { for (int i = 0; i < parts; i++) pal.link.done(p, number + (uint32_t)i); };
    if (number <= moved_) return take_out();  // the power went before this was finished
    if (parts > PARTS_MAX) { damaged_ = true; return take_out(); }
    int hour = 0;
    const int day = today(b, &hour), from_day = day ? day + (hour >= 12) : 0;
    if (seen_ != number) {
        seen_ = number;
        seen_from_ = from_day;
    }
    if (full || now < move_again_at_) return;
    if (moving_ != number) {
        moving_ = number;
        moved_parts_ = 0;
        moving_sum_ = SUM;
    }
    const auto give_up = [&] {
        for (int i = 0; i < parts; i++) Features::remove(p, *this, file(number, i));
        moving_ = 0;
        move_again_at_ = now + RETRY_MS;
    };
    const std::string data = in[at + (size_t)moved_parts_].body.substr(2);
    if (!Features::save(p, *this, file(number, moved_parts_), data)) return give_up();
    moving_sum_ = add_up(moving_sum_, data);
    if (++moved_parts_ < parts) return;

    const uint32_t was = moved_;
    box_.push_back({number, parts, MorningNote::Waiting, first->sent_utc, seen_from_, moving_sum_});
    moved_ = number;
    if (!save(p)) {
        box_.pop_back();
        moved_ = was;
        return give_up();
    }
    moving_ = 0;
    take_out();  // only now that the copy is safe
}

bool MorningVoice::take_damaged(Platform &p) {
    const bool was = damaged_;
    damaged_ = false;
    if (was) changed(p);
    return was;
}

int MorningVoice::waiting(Brain &b) const {
    int n = 0;
    for (const MorningNote &m : box_) n += m.state == MorningNote::Waiting;
    for (size_t i = 0; i < b.pal.link.inbox().size(); i++) {
        const Message &m = b.pal.link.inbox()[i];
        n += m.morning() && m.number > moved_ && b.pal.whole_voice(i);
    }
    return n;
}

// ---- When to play ----

// The oldest one waiting. If it couldn't be moved, it is played from the inbox.
bool MorningVoice::pick(Brain &b, bool any_day, MorningNote &out, bool &in_link) const {
    const int day = today(b);
    const MorningNote *best = nullptr;
    for (const MorningNote &n : box_) {
        // Two days off or more means the clock was wrong when it arrived.
        const bool may = any_day || n.from_day <= day || n.from_day > day + 1;
        if (n.state == MorningNote::Waiting && may && (!best || n.number < best->number)) best = &n;
    }
    if (best) { out = *best; in_link = false; return true; }
    for (size_t i = 0; i < b.pal.link.inbox().size(); i++) {
        const Message &m = b.pal.link.inbox()[i];
        if (!m.morning() || m.number <= moved_ || m.parts() > PARTS_MAX || !b.pal.whole_voice(i)) continue;
        if (&m == b.pal.reading() || (!any_day && (m.number != seen_ || seen_from_ > day))) return false;
        out = {m.number, m.parts(), MorningNote::Waiting, m.sent_utc, 0, 0};
        in_link = true;
        return true;
    }
    return false;
}

static bool wakes(const Alarm &a) { return a.hour >= MorningVoice::WAKE_FROM && a.hour < MorningVoice::WAKE_TO; }

bool MorningVoice::alarm_to_come(Brain &b) const {
    int hour = 0, minute = 0;
    const int day = today(b, &hour, &minute);
    const Alarm &a = b.alarm;
    return a.on && wakes(a) && a.last_rung_day < day && hour * 60 + minute <= a.hour * 60 + a.minute + (int)(Alarm::LATE_SECONDS / 60);
}

// Someone is up, and there was nothing. Anything that comes now is for tomorrow.
void MorningVoice::finish_day(Platform &p, Brain &b) {
    const int day = today(b);
    due_ = Due::No;
    if (up_ == day) return;
    up_ = day;
    changed(p);
}

void MorningVoice::tick(Platform &p, Brain &b, int64_t now) {
    const Ringing ringing = b.ringing();
    if (seen_touches_ != b.touches()) {
        seen_touches_ = b.touches();
        touched_at_ = now;
        touch_ = true;
    }
    MorningNote next;
    bool in_link;
    if (seen_offs_ != b.alarm_offs()) {
        seen_offs_ = b.alarm_offs();
        touch_ = false;
        if (wakes(b.alarm) && b.alarm_off_day() != played_ && !on_screen) {
            if (pick(b, true, next, in_link)) {
                stop_loading();
                b.pal.put_back();  // a note that opened before the alarm rang
                due_ = Due::Alarm;
                due_day_ = b.alarm_off_day();
                due_since_ = now;
            } else {
                finish_day(p, b);
            }
        }
    }
    // From the ring until the screen opens, so nothing else gets in between.
    b.hold_news(on_screen || (due_ != Due::No && now - due_since_ < 5000) || (ringing == Ringing::Alarm && pick(b, true, next, in_link)));
    if (ringing != Ringing::No) return stop_loading();  // while it rings, the clock has nothing else to do

    if (due_ == Due::Alarm && now - due_since_ > ALARM_HOLD_MS) { due_ = Due::No; stop_loading(); }
    if (due_ == Due::Touch && b.quiet()) { due_ = Due::No; stop_loading(); }
    if (due_ == Due::No && touch_ && !on_screen && now - touched_at_ >= POLITE_MS) {
        touch_ = false;
        const int day = today(b);
        if (day && !b.quiet() && day != up_ && day != played_ && now >= not_before_ && !alarm_to_come(b)) {
            if (pick(b, false, next, in_link)) {
                stop_loading();  // forget yesterday's
                due_ = Due::Touch;
                due_day_ = day;
                due_since_ = now;
            } else {
                finish_day(p, b);
            }
        }
    }
    if (due_ != Due::No) return loaded_ ? void() : load_step(p, b);
    if (on_screen) return;
    if (b.utc() && booked_ > today(b) + AHEAD_MAX + 1) {  // this clock had been ahead
        booked_ = today(b);
        changed(p);
    }
    if (unsaved_ && now >= save_again_at_) {
        unsaved_ = !save(p);
        save_again_at_ = now + 60000;
    }
    trash_step(p);
    move_step(p, b, now);
}

// ---- Playing ----

void MorningVoice::stop_loading() {
    now_ = {};
    loaded_ = false;
    packed_ = std::string();
    voice_ = Voice();
    part_ = 0;
}

// One part a tick. If it is missing or damaged, go on to the next one, and say so in More.
void MorningVoice::load_step(Platform &p, Brain &b) {
    if (!now_.number) {
        if (!pick(b, due_ == Due::Alarm, now_, in_link_)) {
            stop_loading();
            return finish_day(p, b);
        }
        part_ = 0;
        packed_.clear();
    }
    if (part_ < now_.parts) {
        if (in_link_) {
            for (const Message &m : b.pal.link.inbox()) if (m.number == now_.number + (uint32_t)part_) packed_ += m.body.substr(2);
        } else {
            packed_ += Features::load(p, *this, file(now_.number, part_));
        }
        part_++;
        return;
    }
    if ((in_link_ || add_up(SUM, packed_) == now_.sum) && voice_unpack(packed_, voice_) && voice_ms(voice_) > 0) {
        packed_ = std::string();
        loaded_ = true;
        return;
    }
    damaged_ = true;
    if (in_link_) for (int i = 0; i < now_.parts; i++) b.pal.link.done(p, now_.number + (uint32_t)i);
    else throw_out(now_.number);
    changed(p);
    stop_loading();
}

MorningNote MorningVoice::take(Voice &out) {
    out = std::move(voice_);
    voice_ = Voice();
    loaded_ = false;
    due_ = Due::No;
    on_screen = true;
    return now_;
}

void MorningVoice::heard(Platform &p, Brain &b) {
    if (!now_.number || played_ == due_day_) return;
    played_ = due_day_;
    up_ = today(b);
    if (in_link_) {  // there was no room to move it, so it can't be kept either
        for (int i = 0; i < now_.parts; i++) b.pal.link.done(p, now_.number + (uint32_t)i);
        moved_ = std::max(moved_, now_.number);
    }
    for (size_t i = box_.size(); i-- > 0;) if (box_[i].state == MorningNote::Heard) throw_out(box_[i].number);
    if (MorningNote *n = find(now_.number)) n->state = MorningNote::Heard;
    changed(p);
    b.mood.cheer(b.now());
}

void MorningVoice::put_off(Brain &b, int64_t ms) {
    due_ = Due::No;
    touch_ = false;
    seen_touches_ = b.touches();
    not_before_ = b.now() + ms;
    stop_loading();
}

bool MorningVoice::keep(Platform &p) { return keep(p, now_.number); }

bool MorningVoice::keep(Platform &p, uint32_t number) {
    MorningNote *n = find(number);
    if (!n || n->state == MorningNote::Waiting) return false;
    if (n->state == MorningNote::Kept) return true;
    if (shelf_full()) return false;
    n->state = MorningNote::Kept;
    changed(p);
    return true;
}

bool MorningVoice::shelf_full() const {
    return std::count_if(box_.begin(), box_.end(), [](const MorningNote &m) { return m.state == MorningNote::Kept; }) >= KEPT_MAX;
}

std::vector<MorningNote> MorningVoice::shelf() const {
    std::vector<MorningNote> all;
    for (const MorningNote &n : box_) if (n.state != MorningNote::Waiting) all.push_back(n);
    std::sort(all.begin(), all.end(), [](const MorningNote &a, const MorningNote &b) { return a.number > b.number; });
    return all;
}

bool MorningVoice::load(Platform &p, uint32_t number, Voice &out) {
    const MorningNote *n = find(number);
    if (!n) return false;
    std::string all;
    for (int i = 0; i < n->parts; i++) all += Features::load(p, *this, file(number, i));
    return add_up(SUM, all) == n->sum && voice_unpack(all, out);
}

void MorningVoice::remove(Platform &p, uint32_t number) {
    const MorningNote *n = find(number);
    if (!n || n->state == MorningNote::Waiting) return;
    throw_out(number);
    changed(p);
}

std::string MorningVoice::news(Brain &b) { return waiting(b) ? "WAITING" : ""; }

// ---- For scripts ----

// Something shaped like speech, since a script has no voice.
static Voice pretend(int ms) {
    Voice v((size_t)VOICE_RATE * (size_t)std::clamp(ms, 600, VOICE_MAX_MS) / 1000);
    double phase = 0;
    for (size_t i = 0; i < v.size(); i++) {
        const double t = i / (double)VOICE_RATE;
        phase += 2 * M_PI * (150 + 40 * sin(t * 5)) / VOICE_RATE;
        double s = 0;
        for (int h = 1; h < 9; h++) s += sin(phase * h) / h;
        v[i] = (int16_t)(9000 * s * fabs(sin(t * 6.1)) * (0.35 + 0.65 * fabs(sin(t * 1.7))));
    }
    return v;
}

// send MS | got MS HOURS_AGO | damage | status
std::string MorningVoice::debug(Platform &p, Brain &b, const std::string &cmd) {
    std::istringstream in(cmd);
    std::string word;
    int ms = 4000, hours = 9;
    in >> word >> ms >> hours;
    if (word == "send") return send(p, b, voice_pack(pretend(ms)));
    if (word == "got") {  // straight into the box
        const std::string all = voice_pack(pretend(ms));
        MorningNote n;
        n.number = 4000000000u + (uint32_t)(box_.size() + trash_.size());  // far from any real one
        for (size_t at = 0; at < all.size(); at += 7998) Features::save(p, *this, file(n.number, n.parts++), all.substr(at, 7998));
        n.sent_utc = b.utc() ? b.utc() - hours * 3600 : 0;
        n.sum = add_up(SUM, all);
        box_.push_back(n);
        changed(p);
    }
    if (word == "damage") for (const MorningNote &n : box_) if (n.state == MorningNote::Waiting) { Features::save(p, *this, file(n.number, 0), "oops"); break; }
    int kept = 0, heard = 0;
    for (const MorningNote &n : box_) { kept += n.state == MorningNote::Kept; heard += n.state == MorningNote::Heard; }
    return "waiting=" + std::to_string(waiting(b)) + " heard=" + std::to_string(heard) + " kept=" + std::to_string(kept) +
           " inbox=" + std::to_string(b.pal.link.inbox().size()) + " ahead=" + std::to_string(ahead(b)) +
           " due=" + std::to_string((int)due_) + " screen=" + std::to_string(on_screen) + " damaged=" + std::to_string(damaged_);
}
