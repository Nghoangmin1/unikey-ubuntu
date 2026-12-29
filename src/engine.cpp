// IBus engine: gõ thẳng vào ứng dụng rồi sửa chữ tại chỗ như UniKey (không gạch chân).
//
// Cách sửa chữ đã gõ ra tuỳ ứng dụng (mutter 50 làm mất mọi phím BackSpace do bộ gõ gửi
// qua Wayland: clutter_input_method_forward_key truyền source_device = NULL):
//   Surrounding  ứng dụng Wayland thường: delete-surrounding-text rồi commit
//   DelChar      terminal Wayland: commit ký tự DEL (0x7f) kèm chữ mới trong một lần
//   BackSpace    ứng dụng X11 (nối thẳng với ibus-daemon): gửi phím BackSpace
//   Preedit      không dùng được cách nào ở trên: giữ từ ở dạng gạch chân tới khi gõ xong
#include <ibus.h>
#include <glib/gstdio.h>

#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "vnword.h"

#define ENGINE_NAME "UnikeyVN"
#define BUS_NAME "org.freedesktop.IBus.UnikeyVN"

// UNIKEY_DEBUG=/đường/dẫn/file: ghi nhật ký (có chứa nội dung gõ, chỉ dùng khi dò lỗi).
static FILE *g_debug = nullptr;
#define DBG(...) do { if (g_debug) { fprintf(g_debug, "%.3f ", g_get_monotonic_time() / 1e6); fprintf(g_debug, __VA_ARGS__); fflush(g_debug); } } while (0)

// ------------------------------------------------------------------ cấu hình
struct Config {
    vn::Options opt;
    bool vietnamese = true;
    bool macro = true;
    bool forcePreedit = false;
    std::map<std::string, std::string> macros;
    gint64 macroMtime = -1;

    static std::string dir() { return std::string(g_get_user_config_dir()) + "/unikey-vn"; }
    static std::string file() { return dir() + "/config.ini"; }
    static std::string macroFile() { return dir() + "/macro.txt"; }
    // Chế độ đang dùng, đúng một chữ "V" hoặc "E". Để file riêng vì chương trình khác cũng
    // đọc và ghi nó: ví dụ để giữ UniKey trong máy ảo Windows theo cùng chế độ.
    static std::string modeFile() { return dir() + "/mode"; }

    void loadMode() {
        char *s = nullptr;
        if (!g_file_get_contents(modeFile().c_str(), &s, nullptr, nullptr)) return;
        if (*s == 'V' || *s == 'E') vietnamese = *s == 'V';
        g_free(s);
    }
    void saveMode() {
        g_mkdir_with_parents(dir().c_str(), 0700);
        GError *e = nullptr;
        if (!g_file_set_contents(modeFile().c_str(), vietnamese ? "V" : "E", 1, &e)) {
            g_warning("Không lưu được chế độ V/E: %s", e->message);
            g_error_free(e);
        }
    }

    void load() {
        GKeyFile *kf = g_key_file_new();
        if (g_key_file_load_from_file(kf, file().c_str(), G_KEY_FILE_NONE, nullptr)) {
            auto b = [&](const char *k, bool &v) {
                GError *e = nullptr;
                gboolean x = g_key_file_get_boolean(kf, "unikey", k, &e);
                if (e) g_error_free(e); else v = x;
            };
            if (char *m = g_key_file_get_string(kf, "unikey", "method", nullptr)) {
                opt.method = g_ascii_strcasecmp(m, "vni") == 0 ? vn::Method::Vni : vn::Method::Telex;
                g_free(m);
            }
            b("vietnamese", vietnamese);   // bản cũ lưu ở đây; nay nằm trong file mode
            b("spell_check", opt.spellCheck);
            b("auto_restore", opt.autoRestore);
            b("modern_tone", opt.modernTone);
            b("brackets", opt.brackets);
            b("macro", macro);
            b("force_preedit", forcePreedit);
        }
        g_key_file_free(kf);
        loadMode();
        saveMode();
        if (!g_file_test(macroFile().c_str(), G_FILE_TEST_EXISTS)) {
            g_mkdir_with_parents(dir().c_str(), 0700);
            g_file_set_contents(macroFile().c_str(),
                                "# Gõ tắt: mỗi dòng một mục, dạng  viết_tắt:nội dung đầy đủ\n"
                                "# Bỏ dấu # ở đầu dòng để dùng. Lưu file là có hiệu lực ngay.\n"
                                "#vn:Việt Nam\n#ko:không\n", -1, nullptr);
        }
    }

    void save() {
        GKeyFile *kf = g_key_file_new();
        g_key_file_set_string(kf, "unikey", "method", opt.method == vn::Method::Vni ? "vni" : "telex");
        g_key_file_set_boolean(kf, "unikey", "spell_check", opt.spellCheck);
        g_key_file_set_boolean(kf, "unikey", "auto_restore", opt.autoRestore);
        g_key_file_set_boolean(kf, "unikey", "modern_tone", opt.modernTone);
        g_key_file_set_boolean(kf, "unikey", "brackets", opt.brackets);
        g_key_file_set_boolean(kf, "unikey", "macro", macro);
        g_key_file_set_boolean(kf, "unikey", "force_preedit", forcePreedit);
        g_mkdir_with_parents(dir().c_str(), 0700);
        GError *e = nullptr;
        if (!g_key_file_save_to_file(kf, file().c_str(), &e)) {
            g_warning("Không lưu được cấu hình: %s", e->message);
            g_error_free(e);
        }
        g_key_file_free(kf);
    }

    // Đọc lại file gõ tắt khi nó thay đổi.
    void refreshMacros() {
        GStatBuf st;
        if (g_stat(macroFile().c_str(), &st) != 0) { macros.clear(); macroMtime = -1; return; }
        gint64 m = gint64(st.st_mtim.tv_sec) * 1000000000 + st.st_mtim.tv_nsec;
        if (m == macroMtime) return;
        macroMtime = m;
        macros.clear();
        char *data = nullptr;
        if (!g_file_get_contents(macroFile().c_str(), &data, nullptr, nullptr)) return;
        if (g_utf8_validate(data, -1, nullptr)) {
            char **lines = g_strsplit(data, "\n", -1);
            for (char **l = lines; *l; l++) {
                char *s = g_strstrip(*l), *c = strchr(s, ':');
                if (*s == '#' || !c || c == s || !c[1]) continue;
                *c = 0;
                macros[g_strchomp(s)] = g_strchug(c + 1);
            }
            g_strfreev(lines);
        }
        g_free(data);
    }
};
static Config cfg;

// -------------------------------------------------------------------- engine
enum class Mode { Surrounding, DelChar, BackSpace, Preedit };

struct State {
    Mode mode = Mode::Preedit;   // chốt ở chữ đầu của mỗi từ
    std::vector<std::u32string> history;  // các dạng đã hiện của từ, để đối chiếu với ứng dụng
    size_t base = 0;             // Preedit: số chữ đầu của từ đã nằm hẳn trong ứng dụng
    bool verified = false;       // ứng dụng đã báo lại đúng những chữ của từ này
    bool bogus = false;          // ô này không báo lại chữ đã gõ (Google Docs, terminal trong VS Code)
    gint64 lastKey = 0;
    // Chỉ xoá chữ khi ứng dụng đã báo nhận đủ những gì gửi trước đó; xoá sớm hơn thì
    // Firefox tính theo vị trí con trỏ cũ và xoá nhầm chỗ. Trong lúc chờ, phím xếp hàng.
    bool acked = false;
    bool pending = false;
    std::u32string target;       // chữ sẽ thay khi ứng dụng báo lại
    std::deque<std::pair<guint, guint>> queue;  // (keyval, state)
    guint timer = 0;
    bool batch = false;          // đang phát lại hàng đợi: ghi vào `out`, chưa gửi gì
    std::u32string out;
    vn::Word word;
    std::u32string shown;        // phần của từ đang nằm trong ứng dụng
    vn::Word prevWord;           // từ ngay trước dấu cách vừa gõ, để BackSpace quay lại sửa
    bool prevValid = false;
    bool shell = true;           // ứng dụng nói chuyện qua GNOME Shell (Wayland)
    bool xim = false;            // ứng dụng X11 dùng giao thức XIM cũ (Java: Burp, ZAP)
    guint purpose = 0;
    guint chord = 0;             // phím Ctrl/Shift đang giữ để nhận tổ hợp Ctrl+Shift
};

typedef struct { IBusEngine parent; State *st; } UkEngine;
typedef struct { IBusEngineClass parent; } UkEngineClass;
G_DEFINE_TYPE(UkEngine, uk_engine, IBUS_TYPE_ENGINE)

static State &S(gpointer e) { return *reinterpret_cast<UkEngine *>(e)->st; }

static void clearWord(State &s) {
    if (s.timer) g_source_remove(s.timer);
    s.timer = 0;
    s.pending = false;
    s.queue.clear();
    s.word.clear();
    s.shown.clear();
    s.history.clear();
    s.base = 0;
    s.prevValid = false;
}

static void commit(IBusEngine *e, const std::u32string &t) {
    if (!t.empty()) ibus_engine_commit_text(e, ibus_text_new_from_string(vn::toUtf8(t).c_str()));
}

static void setShown(State &s, const std::u32string &t) {
    s.shown = t;
    s.history.push_back(t);
    if (s.mode != Mode::Preedit) s.acked = false;
}

static Mode chooseMode(IBusEngine *e) {
    State &s = S(e);
    if (s.batch) return Mode::Surrounding;
    if (cfg.forcePreedit) return Mode::Preedit;
    if (!s.shell) return Mode::BackSpace;
    if (s.purpose == IBUS_INPUT_PURPOSE_TERMINAL) return Mode::DelChar;
    if ((e->client_capabilities & IBUS_CAP_SURROUNDING_TEXT) && !s.bogus) return Mode::Surrounding;
    return Mode::Preedit;
}

static void showPreedit(IBusEngine *e, const std::u32string &t) {
    IBusText *x = ibus_text_new_from_string(vn::toUtf8(t).c_str());
    if (!t.empty()) ibus_text_append_attribute(x, IBUS_ATTR_TYPE_UNDERLINE, IBUS_ATTR_UNDERLINE_SINGLE, 0, -1);
    ibus_engine_update_preedit_text_with_mode(e, x, guint(t.size()), !t.empty(), IBUS_ENGINE_PREEDIT_COMMIT);
}

// Kết thúc từ đang gạch chân: đưa hẳn vào ứng dụng.
static void flushPreedit(IBusEngine *e) {
    State &s = S(e);
    if (s.mode != Mode::Preedit || s.shown.size() <= s.base) return;
    showPreedit(e, U"");
    commit(e, s.shown.substr(s.base));
}

static void forwardBackSpace(IBusEngine *e, size_t n) {
    while (n-- > 0) {
        ibus_engine_forward_key_event(e, IBUS_KEY_BackSpace, 14, 0);
        ibus_engine_forward_key_event(e, IBUS_KEY_BackSpace, 14, IBUS_RELEASE_MASK);
    }
}

// libX11 làm rơi đoạn Unicode nằm cuối chuỗi XIM hoặc dài hơn một chữ ("ư", "ươ" mất, "ư " thì không):
// tách ra để sau mỗi chữ Unicode luôn có ký tự thường, thiếu thì thêm dấu cách rồi xoá đi.
static void commitXim(IBusEngine *e, const std::u32string &t) {
    for (size_t i = 0; i < t.size();) {
        size_t j = i;
        while (j < t.size() && !(t[j] >= 0x100 && (j + 1 == t.size() || t[j + 1] >= 0x100))) j++;
        if (j == t.size()) { commit(e, t.substr(i)); return; }
        commit(e, t.substr(i, j + 1 - i) + U' ');
        g_usleep(15000);
        forwardBackSpace(e, 1);
        g_usleep(15000);
        i = j + 1;
    }
}

// Đổi `shown` trong ứng dụng thành `want`.
static void replaceShown(IBusEngine *e, const std::u32string &want) {
    State &s = S(e);
    size_t k = 0;
    while (k < s.shown.size() && k < want.size() && s.shown[k] == want[k]) k++;
    size_t del = s.shown.size() - k;
    std::u32string add = want.substr(k);
    if (s.batch) {
        s.out.resize(s.out.size() - MIN(del, s.out.size()));
        s.out += add;
        setShown(s, want);
        return;
    }
    DBG("replace mode=%d del=%zu add='%s'\n", int(s.mode), del, vn::toUtf8(add).c_str());
    switch (s.mode) {
    case Mode::Preedit:
        if (k < s.base) {        // phải sửa cả chữ đã nằm trong ứng dụng
            showPreedit(e, U"");
            ibus_engine_delete_surrounding_text(e, -int(s.base - k), guint(s.base - k));
            commit(e, add);
            s.mode = Mode::Surrounding;
            s.base = 0;
            break;
        }
        showPreedit(e, want.substr(s.base));
        break;
    case Mode::DelChar:
        commit(e, std::u32string(del, U'\x7f') + add);
        break;
    case Mode::Surrounding:
        if (del) ibus_engine_delete_surrounding_text(e, -int(del), guint(del));
        commit(e, add);
        break;
    case Mode::BackSpace:
        forwardBackSpace(e, del);
        // Ứng dụng X11 nhận phím và chữ commit qua hai đường khác nhau; chờ phím tới trước.
        if (del) g_usleep(15000);
        if (s.xim) commitXim(e, add);
        else commit(e, add);
        break;
    }
    setShown(s, want);
}

// ---- chờ ứng dụng báo lại rồi mới sửa
static gboolean processKey(IBusEngine *e, guint keyval, guint state);

// Làm nốt việc đang chờ rồi phát lại các phím đã xếp hàng. Kết quả phải gộp thành một lần xoá và
// một lần commit: mutter gom các commit sát nhau vào một gói và ứng dụng chỉ nhận chuỗi cuối cùng.
static void resume(IBusEngine *e) {
    State &s = S(e);
    if (!s.pending) return;
    if (s.timer) g_source_remove(s.timer);
    s.timer = 0;
    s.pending = false;
    auto queue = std::move(s.queue);
    s.queue.clear();
    if (s.mode == Mode::Preedit) {
        if (s.shown.size() > s.base) showPreedit(e, U"");
        s.shown.resize(s.base);
        s.base = 0;
        s.mode = Mode::Surrounding;
    }
    const std::u32string orig = s.shown;
    size_t extra = 0;            // số chữ phải xoá thêm ở trước từ
    s.batch = true;
    s.out = orig;
    replaceShown(e, s.target);
    for (auto [keyval, state] : queue) {
        if (processKey(e, keyval, state)) continue;
        if (keyval != IBUS_KEY_BackSpace) s.out += char32_t(ibus_keyval_to_unicode(keyval));
        else if (s.out.empty()) extra++;
        else s.out.pop_back();
    }
    s.batch = false;
    size_t k = 0;
    while (!extra && k < orig.size() && k < s.out.size() && orig[k] == s.out[k]) k++;
    size_t del = orig.size() - k + extra;
    DBG("resume del=%zu add='%s'\n", del, vn::toUtf8(s.out.substr(k)).c_str());
    if (del) ibus_engine_delete_surrounding_text(e, -int(del), guint(del));
    commit(e, s.out.substr(k));
    s.acked = false;
}

static void changeTo(IBusEngine *e, const std::u32string &want) {
    State &s = S(e);
    size_t inApp = s.mode == Mode::Surrounding ? s.shown.size() : s.mode == Mode::Preedit ? s.base : 0;
    if (s.batch || s.acked || want.compare(0, inApp, s.shown, 0, inApp) == 0) { replaceShown(e, want); return; }
    s.pending = true;
    s.target = want;
    s.timer = g_timeout_add(60, [](gpointer p) -> gboolean {
        IBusEngine *e = IBUS_ENGINE(p);
        DBG("hết giờ chờ ứng dụng báo lại\n");
        S(e).timer = 0;
        S(e).bogus = !S(e).verified;
        resume(e);
        return G_SOURCE_REMOVE;
    }, e);
}

// ---- menu trên thanh trên cùng
static IBusText *T(const char *s) { return ibus_text_new_from_string(s); }
static IBusPropState chk(bool b) { return b ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED; }

static IBusProperty *modeProp() {
    IBusProperty *p = ibus_property_new("InputMode", PROP_TYPE_TOGGLE, T("Gõ tiếng Việt (Ctrl+Shift)"), nullptr,
                                        nullptr, TRUE, TRUE, chk(cfg.vietnamese), nullptr);
    ibus_property_set_symbol(p, T(cfg.vietnamese ? "V" : "E"));
    return p;
}

static void registerProps(IBusEngine *e) {
    IBusPropList *l = ibus_prop_list_new();
    auto add = [&](const char *key, IBusPropType t, const char *label, bool on) {
        ibus_prop_list_append(l, ibus_property_new(key, t, T(label), nullptr, nullptr, TRUE, TRUE, chk(on), nullptr));
    };
    bool vni = cfg.opt.method == vn::Method::Vni;
    ibus_prop_list_append(l, modeProp());
    add("telex", PROP_TYPE_RADIO, "Kiểu gõ Telex", !vni);
    add("vni", PROP_TYPE_RADIO, "Kiểu gõ VNI", vni);
    add("spell", PROP_TYPE_TOGGLE, "Kiểm tra chính tả", cfg.opt.spellCheck);
    add("restore", PROP_TYPE_TOGGLE, "Tự khôi phục phím với từ sai", cfg.opt.autoRestore);
    add("modern", PROP_TYPE_TOGGLE, "Đặt dấu oà, uý (thay vì òa, úy)", cfg.opt.modernTone);
    add("brackets", PROP_TYPE_TOGGLE, "Telex: gõ [ ] thành ơ ư", cfg.opt.brackets);
    add("macro", PROP_TYPE_TOGGLE, "Cho phép gõ tắt", cfg.macro);
    add("preedit", PROP_TYPE_TOGGLE, "Luôn gạch chân từ đang gõ (khi ứng dụng gõ lỗi)", cfg.forcePreedit);
    add("macro-edit", PROP_TYPE_NORMAL, "Sửa bảng gõ tắt…", false);
    ibus_engine_register_properties(e, l);
}

static IBusEngine *g_focused = nullptr;   // engine của ô nhập gần nhất, để báo chữ V/E lên thanh

static void setVietnamese(IBusEngine *e, bool on) {
    if (e) resume(e);
    cfg.vietnamese = on;
    if (!e) return;
    flushPreedit(e);
    clearWord(S(e));
    ibus_engine_update_property(e, modeProp());
}
static void toggleVietnamese(IBusEngine *e) {
    setVietnamese(e, !cfg.vietnamese);
    cfg.saveMode();
}
// Theo file mode nếu chương trình khác đã đổi nó.
static void followModeFile() {
    bool now = cfg.vietnamese;
    cfg.loadMode();
    bool want = cfg.vietnamese;
    cfg.vietnamese = now;
    if (want != now) { DBG("mode từ ngoài: %c\n", want ? 'V' : 'E'); setVietnamese(g_focused, want); }
}

static void uk_property_activate(IBusEngine *e, const gchar *name, guint) {
    std::string n = name;
    if (n == "InputMode") { toggleVietnamese(e); return; }
    if (n == "macro-edit") {
        char *uri = g_filename_to_uri(Config::macroFile().c_str(), nullptr, nullptr);
        GError *err = nullptr;
        if (!g_app_info_launch_default_for_uri(uri, nullptr, &err)) { g_warning("%s", err->message); g_error_free(err); }
        g_free(uri);
        return;
    }
    if (n == "telex") cfg.opt.method = vn::Method::Telex;
    else if (n == "vni") cfg.opt.method = vn::Method::Vni;
    else if (n == "spell") cfg.opt.spellCheck = !cfg.opt.spellCheck;
    else if (n == "restore") cfg.opt.autoRestore = !cfg.opt.autoRestore;
    else if (n == "modern") cfg.opt.modernTone = !cfg.opt.modernTone;
    else if (n == "brackets") cfg.opt.brackets = !cfg.opt.brackets;
    else if (n == "macro") cfg.macro = !cfg.macro;
    else if (n == "preedit") cfg.forcePreedit = !cfg.forcePreedit;
    else return;
    cfg.save();
    flushPreedit(e);
    clearWord(S(e));
    registerProps(e);
}

// ---- phím
static bool isModifier(guint k) {
    return (k >= IBUS_KEY_Shift_L && k <= IBUS_KEY_Hyper_R) || (k >= IBUS_KEY_ISO_Lock && k <= IBUS_KEY_ISO_Level5_Lock) ||
           k == IBUS_KEY_Mode_switch || k == IBUS_KEY_Num_Lock;
}

// Ctrl+Shift nhấn rồi thả, không kèm phím nào khác => đổi V/E.
static void trackChord(IBusEngine *e, guint keyval, guint state, bool release) {
    State &s = S(e);
    enum { CTRL = 1, SHIFT = 2, BOTH = 3, ARMED = 4 };
    guint bit = (keyval == IBUS_KEY_Control_L || keyval == IBUS_KEY_Control_R) ? CTRL
              : (keyval == IBUS_KEY_Shift_L || keyval == IBUS_KEY_Shift_R) ? SHIFT : 0;
    if (!bit) { s.chord = 0; return; }
    if (!release) {
        // Dựa cả vào phím đang giữ sẵn: giữ Ctrl gõ Shift nhiều lần, hay bấm Shift ngay sau Ctrl+C.
        s.chord = bit | (state & IBUS_CONTROL_MASK ? CTRL : 0) | (state & IBUS_SHIFT_MASK ? SHIFT : 0);
        if ((s.chord & BOTH) == BOTH) s.chord |= ARMED;
    } else {
        if (s.chord & ARMED) toggleVietnamese(e);
        s.chord = 0;
    }
}

static gboolean uk_process_key_event(IBusEngine *e, guint keyval, guint, guint state) {
    State &s = S(e);
    bool release = state & IBUS_RELEASE_MASK;
    DBG("key %s%s state=%x\n", ibus_keyval_name(keyval), release ? " up" : "", state);
    if (isModifier(keyval)) { trackChord(e, keyval, state, release); return FALSE; }
    if (release) return FALSE;
    s.chord = 0;

    if (s.pending) {
        gunichar c = ibus_keyval_to_unicode(keyval);
        bool plain = !(state & (IBUS_CONTROL_MASK | IBUS_MOD1_MASK | IBUS_MOD4_MASK | IBUS_SUPER_MASK));
        if (plain && ((c >= 0x20 && c != 0x7f) || keyval == IBUS_KEY_BackSpace)) {
            s.queue.emplace_back(keyval, state);
            return TRUE;
        }
        resume(e);
    }
    return processKey(e, keyval, state);
}

static gboolean processKey(IBusEngine *e, guint keyval, guint state) {
    State &s = S(e);
    bool secret = s.purpose == IBUS_INPUT_PURPOSE_PASSWORD || s.purpose == IBUS_INPUT_PURPOSE_PIN;
    bool shortcut = state & (IBUS_CONTROL_MASK | IBUS_MOD1_MASK | IBUS_MOD4_MASK | IBUS_SUPER_MASK | IBUS_HYPER_MASK | IBUS_META_MASK);
    if (!cfg.vietnamese || secret || shortcut) { flushPreedit(e); clearWord(s); return FALSE; }
    s.lastKey = g_get_monotonic_time();

    if (keyval == IBUS_KEY_BackSpace) {
        if (s.word.empty()) {
            if (s.prevValid && s.mode != Mode::Preedit) { s.word = s.prevWord; setShown(s, s.word.display(cfg.opt)); }
            s.prevValid = false;
            return FALSE;
        }
        s.word.backspace(cfg.opt);
        auto want = s.word.display(cfg.opt);
        if ((s.mode != Mode::Preedit || s.shown.size() <= s.base) && want == s.shown.substr(0, s.shown.size() - 1)) {
            if (s.base > want.size()) s.base = want.size();
            setShown(s, want); return FALSE; }
        changeTo(e, want);
        return TRUE;
    }

    char32_t ch = ibus_keyval_to_unicode(keyval);
    bool keypad = keyval >= IBUS_KEY_KP_Space && keyval <= IBUS_KEY_KP_9;
    if (!keypad && vn::Word::accepts(ch, cfg.opt)) {
        bool first = s.word.empty();
        if (first) {
            clearWord(s);
            s.mode = chooseMode(e);
            s.verified = s.acked = false;
        }
        s.word.feed(char(ch), cfg.opt);
        auto want = s.word.display(cfg.opt);
        if (!first && !s.batch && s.mode == Mode::Surrounding && !s.verified && want.compare(0, s.shown.size(), s.shown) == 0) {
            // Chữ đã vào ứng dụng mà ứng dụng không báo lại đúng: phần còn lại của từ để gạch chân cho chắc.
            s.mode = Mode::Preedit;
            s.base = s.shown.size();
            s.bogus = true;
        }
        if (s.mode != Mode::Preedit && want == s.shown + ch) { setShown(s, want); return FALSE; }   // không đổi gì: để phím đi thẳng
        changeTo(e, want);
        return TRUE;
    }

    // Hết từ.
    bool enter = keyval == IBUS_KEY_Return || keyval == IBUS_KEY_KP_Enter || keyval == IBUS_KEY_Tab;
    bool changed = false;
    vn::Word done = s.word;
    if (((ch >= 0x20 && ch != 0x7f) || enter) && !s.word.empty()) {
        if (cfg.macro) {
            cfg.refreshMacros();
            auto it = cfg.macros.find(vn::toUtf8(s.shown));
            if (it == cfg.macros.end()) it = cfg.macros.find(s.word.raw());
            if (it != cfg.macros.end()) { changeTo(e, vn::fromUtf8(it->second)); changed = true; }
        }
        if (!changed && s.word.shouldRestore(cfg.opt)) { changeTo(e, vn::fromUtf8(s.word.raw())); changed = true; }
        if (s.pending) {
            if (!enter) { s.queue.emplace_back(keyval, state); return TRUE; }   // phím này chờ cùng
            resume(e);
        }
    }
    flushPreedit(e);
    clearWord(s);
    if (!changed && !done.empty() && keyval == IBUS_KEY_space) { s.prevWord = done; s.prevValid = true; }
    return FALSE;
}

// ---- vòng đời
static void uk_enable(IBusEngine *e) {
    clearWord(S(e));
    ibus_engine_get_surrounding_text(e, nullptr, nullptr, nullptr);   // xin ứng dụng gửi văn bản quanh con trỏ
}
static void uk_disable(IBusEngine *e) { clearWord(S(e)); }

static void uk_focus_in_id(IBusEngine *e, const gchar *path, const gchar *client) {
    State &s = S(e);
    DBG("focus in %s %s\n", path, client);
    g_focused = e;
    clearWord(s);
    s.chord = 0;
    s.verified = s.bogus = false;
    s.xim = client && g_str_has_prefix(client, "xim");
    s.shell = !client || g_str_has_prefix(client, "gnome-shell") || g_str_has_prefix(client, "fake");
    followModeFile();   // phòng khi hệ thống hết hạn mức inotify nên không theo dõi được file
    registerProps(e);
    ibus_engine_get_surrounding_text(e, nullptr, nullptr, nullptr);   // phải xin lại cho từng ô nhập
}
static void uk_focus_out_id(IBusEngine *e, const gchar *) {
    DBG("focus out\n");
    clearWord(S(e));
}

static void uk_reset(IBusEngine *e) {
    State &s = S(e);
    // GTK gọi reset ngay sau mỗi lần chính ta xoá/commit; chỉ reset do người dùng (bấm chuột) mới tính.
    bool ours = s.mode != Mode::Preedit && g_get_monotonic_time() - s.lastKey < 200000;
    DBG("reset%s\n", ours ? " (bỏ qua)" : "");
    if (!ours) clearWord(s);
}

static void uk_set_content_type(IBusEngine *e, guint purpose, guint hints) {
    DBG("content type purpose=%u hints=%x\n", purpose, hints);
    S(e).purpose = purpose;
}

static void uk_set_surrounding_text(IBusEngine *e, IBusText *text, guint cursor, guint anchor) {
    DBG("surrounding '%s' cursor=%u anchor=%u\n", text ? ibus_text_get_text(text) : "(null)", cursor, anchor);
    IBUS_ENGINE_CLASS(uk_engine_parent_class)->set_surrounding_text(e, text, cursor, anchor);
    State &s = S(e);
    if (!text) return;
    std::u32string before = vn::fromUtf8(ibus_text_get_text(text)).substr(0, MIN(cursor, anchor));
    auto endsWith = [&](const std::u32string &h) {
        return !h.empty() && before.size() >= h.size() && before.compare(before.size() - h.size(), h.size(), h) == 0;
    };
    // Chỉ xét khi ứng dụng đang giữ ít nhất một chữ của từ hiện tại.
    if (s.word.empty() || !(s.mode == Mode::Surrounding || (s.mode == Mode::Preedit && s.base))) return;
    bool match = false;
    for (auto &h : s.history) match = match || endsWith(h);
    // Con trỏ đã sang chỗ khác (bấm chuột...) chứ không phải tin báo đến trễ.
    if (!match && s.mode == Mode::Surrounding && s.verified && g_get_monotonic_time() - s.lastKey > 300000) {
        clearWord(s);
        return;
    }
    s.verified = match;
    s.bogus = !match;
    s.acked = endsWith(s.mode == Mode::Surrounding ? s.shown : s.shown.substr(0, s.base));
    if (s.acked && s.pending) resume(e);
}

static void uk_engine_init(UkEngine *e) { e->st = new State; }
static void uk_destroy(IBusObject *o) {
    UkEngine *e = reinterpret_cast<UkEngine *>(o);
    if (g_focused == &e->parent) g_focused = nullptr;
    if (e->st) clearWord(*e->st);
    delete e->st;
    e->st = nullptr;
    IBUS_OBJECT_CLASS(uk_engine_parent_class)->destroy(o);
}

static void uk_engine_class_init(UkEngineClass *k) {
    IBUS_OBJECT_CLASS(k)->destroy = uk_destroy;
    IBusEngineClass *c = IBUS_ENGINE_CLASS(k);
    c->process_key_event = uk_process_key_event;
    c->enable = uk_enable;
    c->disable = uk_disable;
    c->focus_in_id = uk_focus_in_id;
    c->focus_out_id = uk_focus_out_id;
    c->reset = uk_reset;
    c->property_activate = uk_property_activate;
    c->set_content_type = uk_set_content_type;
    c->set_surrounding_text = uk_set_surrounding_text;
}

static IBusEngine *createEngine(IBusFactory *f, const gchar *name, gpointer) {
    static int id = 0;
    char *path = g_strdup_printf("/org/freedesktop/IBus/Engine/UnikeyVN/%d", ++id);
    IBusEngine *e = IBUS_ENGINE(g_object_new(uk_engine_get_type(), "engine-name", name, "object-path", path, "connection",
                                             ibus_service_get_connection(IBUS_SERVICE(f)), "has-focus-id", TRUE, nullptr));
    g_free(path);
    return e;
}

int main() {
    if (const char *p = g_getenv("UNIKEY_DEBUG")) g_debug = fopen(p, "ae");
    ibus_init();
    cfg.load();
    IBusBus *bus = ibus_bus_new();
    if (!ibus_bus_is_connected(bus)) { g_printerr("Không kết nối được ibus-daemon\n"); return 1; }
    g_signal_connect(bus, "disconnected", G_CALLBACK(+[](IBusBus *, gpointer) { ibus_quit(); }), nullptr);
    IBusFactory *f = ibus_factory_new(ibus_bus_get_connection(bus));
    g_object_ref_sink(f);
    g_signal_connect(f, "create-engine", G_CALLBACK(createEngine), nullptr);
    ibus_bus_request_name(bus, BUS_NAME, 0);
    GFile *mf = g_file_new_for_path(Config::modeFile().c_str());
    GFileMonitor *mon = g_file_monitor_file(mf, G_FILE_MONITOR_NONE, nullptr, nullptr);
    if (mon) {
        g_file_monitor_set_rate_limit(mon, 50);
        g_signal_connect(mon, "changed", G_CALLBACK(+[](GFileMonitor *, GFile *, GFile *, GFileMonitorEvent, gpointer) { followModeFile(); }), nullptr);
    }
    ibus_main();
    return 0;
}
