#include "vnword.h"

#include <cstring>

namespace vn {
namespace {

// ---------------------------------------------------------------- bảng chữ
const char32_t *const kVowels[] = {
    U"aáàảãạ", U"ăắằẳẵặ", U"âấầẩẫậ", U"eéèẻẽẹ", U"êếềểễệ", U"iíìỉĩị",
    U"oóòỏõọ", U"ôốồổỗộ", U"ơớờởỡợ", U"uúùủũụ", U"ưứừửữự", U"yýỳỷỹỵ",
};
const char32_t *const kVowelsUpper[] = {
    U"AÁÀẢÃẠ", U"ĂẮẰẲẴẶ", U"ÂẤẦẨẪẬ", U"EÉÈẺẼẸ", U"ÊẾỀỂỄỆ", U"IÍÌỈĨỊ",
    U"OÓÒỎÕỌ", U"ÔỐỒỔỖỘ", U"ƠỚỜỞỠỢ", U"UÚÙỦŨỤ", U"ƯỨỪỬỮỰ", U"YÝỲỶỸỴ",
};

int vowelRow(char base, Mark m) {
    switch (base) {
    case 'a': return m == M_BREVE ? 1 : m == M_HAT ? 2 : 0;
    case 'e': return m == M_HAT ? 4 : 3;
    case 'i': return 5;
    case 'o': return m == M_HAT ? 7 : m == M_HORN ? 8 : 6;
    case 'u': return m == M_HORN ? 10 : 9;
    case 'y': return 11;
    }
    return -1;
}

bool isVowel(char c) { return c && std::strchr("aeiouy", c); }
bool isUpper(char c) { return c >= 'A' && c <= 'Z'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || isUpper(c); }
char lower(char c) { return isUpper(c) ? char(c + 32) : c; }

// --------------------------------------------------------------- chính tả
const char *const kInitials[] = {
    "",  "b", "c",  "ch",  "d",  "đ", "dz", "g", "gh", "gi", "h",  "k",  "kh", "l", "m",
    "n", "ng", "ngh", "nh", "p", "ph", "q", "qu", "r", "s", "t", "th", "tr", "v", "x", "z",
};

const char *const kRhymes[] = {
    "a", "ac", "ach", "ai", "am", "an", "ang", "anh", "ao", "ap", "at", "au", "ay",
    "ăc", "ăk", "ăm", "ăn", "ăng", "ăp", "ăt",
    "âc", "âm", "ân", "âng", "âp", "ât", "âu", "ây",
    "e", "ec", "em", "en", "eng", "eo", "ep", "et",
    "ê", "êch", "êm", "ên", "ênh", "êp", "êt", "êu",
    "i", "ia", "ich", "iêc", "iêm", "iên", "iêng", "iêp", "iêt", "iêu", "im", "in", "inh", "ip", "it", "iu",
    "o", "oa", "oac", "oach", "oai", "oam", "oan", "oang", "oanh", "oao", "oap", "oat", "oay",
    "oăc", "oăm", "oăn", "oăng", "oăt", "oe", "oen", "oeo", "oet",
    "oc", "oi", "om", "on", "ong", "ooc", "oong", "op", "ot",
    "ô", "ôc", "ôi", "ôm", "ôn", "ông", "ôp", "ôt",
    "ơ", "ơi", "ơm", "ơn", "ơp", "ơt",
    "u", "ua", "uc", "ui", "um", "un", "ung", "up", "ut",
    "uân", "uâng", "uât", "uây", "uê", "uêch", "uênh", "uêu",
    "uôc", "uôi", "uôm", "uôn", "uông", "uôt", "uơ",
    "uy", "uya", "uych", "uyên", "uyêt", "uyn", "uynh", "uyp", "uyt", "uyu",
    "ư", "ưa", "ưc", "ưi", "ưm", "ưn", "ưng", "ưt", "ưu",
    "ươc", "ươi", "ươm", "ươn", "ương", "ươp", "ươt", "ươu",
    "y", "yêm", "yên", "yêng", "yêt", "yêu",
};
// Các vần chỉ đi sau "qu".
const char *const kRhymesQu[] = {"ych", "yn", "ynh", "yt", "yp", "yu"};

struct Letter { char base; Mark mark; };
using Pattern = std::vector<Letter>;

Pattern parse(const char *s) {
    Pattern p;
    for (char32_t c : fromUtf8(s)) {
        switch (c) {
        case U'ă': p.push_back({'a', M_BREVE}); break;
        case U'â': p.push_back({'a', M_HAT}); break;
        case U'ê': p.push_back({'e', M_HAT}); break;
        case U'ô': p.push_back({'o', M_HAT}); break;
        case U'ơ': p.push_back({'o', M_HORN}); break;
        case U'ư': p.push_back({'u', M_HORN}); break;
        case U'đ': p.push_back({'d', M_BAR}); break;
        default: p.push_back({char(c), M_NONE});
        }
    }
    return p;
}

template <size_t N> std::vector<Pattern> parseAll(const char *const (&a)[N]) {
    std::vector<Pattern> v;
    for (auto s : a) v.push_back(parse(s));
    return v;
}

const std::vector<Pattern> &initials() { static const auto v = parseAll(kInitials); return v; }
const std::vector<Pattern> &rhymes() { static const auto v = parseAll(kRhymes); return v; }
const std::vector<Pattern> &rhymesQu() { static const auto v = parseAll(kRhymesQu); return v; }

// exact: khớp trọn vẹn cả dấu. Ngược lại: đoạn [b,e) còn có thể gõ tiếp thành p.
bool fits(const std::vector<Unit> &u, size_t b, size_t e, const Pattern &p, bool exact) {
    size_t n = e - b;
    if (exact ? n != p.size() : n > p.size()) return false;
    for (size_t i = 0; i < n; i++) {
        if (u[b + i].base != p[i].base) return false;
        Mark m = u[b + i].mark;
        if (m != p[i].mark && (exact || m != M_NONE)) return false;
    }
    return true;
}

bool fitsAny(const std::vector<Unit> &u, size_t b, size_t e, const std::vector<Pattern> &ps, bool exact) {
    for (auto &p : ps)
        if (fits(u, b, e, p, exact)) return true;
    return false;
}

}  // namespace

// ------------------------------------------------------------------ UTF-8
std::string toUtf8(const std::u32string &s) {
    std::string r;
    for (char32_t c : s) {
        if (c < 0x80) r += char(c);
        else if (c < 0x800) { r += char(0xC0 | c >> 6); r += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { r += char(0xE0 | c >> 12); r += char(0x80 | (c >> 6 & 63)); r += char(0x80 | (c & 63)); }
        else { r += char(0xF0 | c >> 18); r += char(0x80 | (c >> 12 & 63)); r += char(0x80 | (c >> 6 & 63)); r += char(0x80 | (c & 63)); }
    }
    return r;
}

std::u32string fromUtf8(const std::string &s) {
    std::u32string r;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i++];
        int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        char32_t v = n == 0 ? c : c & (0x3F >> n);
        while (n-- > 0 && i < s.size()) v = v << 6 | (s[i++] & 0x3F);
        r += v;
    }
    return r;
}

// ------------------------------------------------------------ phân tích từ
bool Word::accepts(char32_t c, const Options &opt) {
    if (c >= 128) return false;
    if (isLetter(char(c))) return true;
    if (opt.method == Method::Vni) return c >= '0' && c <= '9';
    return opt.brackets && std::strchr("[]{}", int(c)) && c;
}

// Vị trí bắt đầu vần. "u" trong "qu" và "i" trong "gi"+nguyên âm thuộc phụ âm đầu.
size_t Word::rhymeStart() const {
    size_t n = units_.size(), i = 0;
    while (i < n && !isVowel(units_[i].base)) i++;
    if (i == 1 && n > 1 && units_[0].base == 'q' && units_[1].base == 'u') return 2;
    if (i == 1 && n > 2 && units_[0].base == 'g' && units_[1].base == 'i' && isVowel(units_[2].base)) return 2;
    return i;
}

bool Word::hasVowel() const { return rhymeStart() < units_.size(); }

bool Word::hasDiacritics() const {
    if (tone_) return true;
    for (auto &u : units_)
        if (u.mark) return true;
    return false;
}

bool Word::match(bool exact) const {
    size_t n = units_.size();
    if (!n) return true;
    size_t rs = rhymeStart();
    if (rs >= n) return fitsAny(units_, 0, n, initials(), false);

    // Vần tắc (c, ch, p, t, k) chỉ đi với sắc và nặng.
    if (tone_ == T_HUYEN || tone_ == T_HOI || tone_ == T_NGA) {
        char last = units_[n - 1].base;
        if (std::strchr("cptk", last) || (last == 'h' && units_[n - 2].base == 'c')) return false;
    }
    if (rs == 1 && units_[0].base == 'c' && std::strchr("eiy", units_[1].base)) return false;

    auto tryAt = [&](size_t at) {
        // Phụ âm đầu: "d" có thể chờ gõ thêm d nên chấp nhận như thường.
        if (!fitsAny(units_, 0, at, initials(), true)) return false;
        if (fitsAny(units_, at, n, rhymes(), exact)) return true;
        return at == 2 && units_[0].base == 'q' && fitsAny(units_, at, n, rhymesQu(), exact);
    };
    if (tryAt(rs)) return true;
    // "giếng", "giết": g + iêng, g + iêt
    return rs == 2 && units_[0].base == 'g' && units_[1].base == 'i' && tryAt(1);
}

int Word::tonePosition(const Options &opt) const {
    size_t n = units_.size(), b = rhymeStart();
    if (b >= n) return -1;
    size_t e = b;
    while (e < n && isVowel(units_[e].base)) e++;
    for (size_t i = e; i-- > b;)
        if (units_[i].mark) return int(i);
    size_t cnt = e - b;
    if (cnt == 1) return int(b);
    if (e < n) return int(e - 1);          // có phụ âm cuối: toán, huýt
    if (cnt >= 3) return int(b + 1);       // ngoài, khuỷu, khoeo
    char x = units_[b].base, y = units_[b + 1].base;
    bool glide = (x == 'o' && (y == 'a' || y == 'e')) || (x == 'u' && y == 'y');
    return int(glide && opt.modernTone ? b + 1 : b);
}

std::u32string Word::display(const Options &opt) const {
    std::u32string r;
    int tp = tone_ ? tonePosition(opt) : -1;
    for (size_t i = 0; i < units_.size(); i++) {
        const Unit &u = units_[i];
        int row = vowelRow(u.base, u.mark);
        if (row >= 0) r += (u.upper ? kVowelsUpper : kVowels)[row][int(i) == tp ? tone_ : 0];
        else if (u.base == 'd' && u.mark == M_BAR) r += u.upper ? U'Đ' : U'đ';
        else r += char32_t(u.upper ? u.base - 32 : u.base);
    }
    return r;
}

bool Word::shouldRestore(const Options &opt) const {
    if (!opt.autoRestore || !opt.spellCheck || literal_ || edited_ || !hasDiacritics()) return false;
    if (!hasVowel()) return false;               // đc, đt, đk...
    if (units_.size() == 1) return false;        // gõ riêng một chữ: ă, â, ơ
    return !match(true);
}

std::string Word::canonicalRaw(const Options &opt) const {
    bool vni = opt.method == Method::Vni;
    std::string r;
    for (auto &u : units_) {
        char c = u.upper ? char(u.base - 32) : u.base;
        r += c;
        switch (u.mark) {
        case M_NONE: break;
        case M_HAT: r += vni ? '6' : u.base; break;
        case M_HORN: r += vni ? '7' : 'w'; break;
        case M_BREVE: r += vni ? '8' : 'w'; break;
        case M_BAR: r += vni ? '9' : 'd'; break;
        }
    }
    if (tone_) r += vni ? char('0' + tone_) : " sfrxj"[tone_];
    return r;
}

// ------------------------------------------------------------- xử lý phím
void Word::appendPlain(char c) {
    Unit u;
    u.base = lower(c);
    u.upper = isUpper(c);
    units_.push_back(u);
}

void Word::append(char c, const Options &opt) {
    appendPlain(c);
    // "ưo"/"uơ" + chữ khác => "ươ": nguwoi, thuowng...
    size_t n = units_.size(), b = rhymeStart();
    if (n >= 3 && n - 3 >= b && units_[n - 3].base == 'u' && units_[n - 2].base == 'o' &&
        (units_[n - 3].mark == M_HORN) != (units_[n - 2].mark == M_HORN) && units_[n - 2].mark != M_HAT) {
        Mark mu = units_[n - 3].mark, mo = units_[n - 2].mark;
        units_[n - 3].mark = units_[n - 2].mark = M_HORN;
        if (!match(false)) { units_[n - 3].mark = mu; units_[n - 2].mark = mo; }
    }
    // Không còn là tiếng Việt nữa (win, text, file...) => trả lại phím gốc ngay.
    if (opt.spellCheck && opt.autoRestore && !edited_ && hasVowel() && hasDiacritics() && !match(false)) {
        units_.clear();
        tone_ = T_NONE;
        for (char k : raw_) appendPlain(k);
        literal_ = true;
    }
}

// Sau khi người dùng gõ lặp để huỷ dấu: thêm chính phím đó và coi chữ hiện tại là gốc.
void Word::undone(char c, const Options &opt) {
    if (c) appendPlain(c);
    raw_ = canonicalRaw(opt);
}

bool Word::applyTone(Tone t, char c, const Options &opt) {
    if (!hasVowel()) return false;
    if (t == T_NONE) {
        if (!tone_) return false;
        tone_ = T_NONE;
        return true;
    }
    if (tone_ == t) {
        tone_ = T_NONE;
        literal_ = true;
        undone(c, opt);
        return true;
    }
    Tone old = tone_;
    tone_ = t;
    if (ok(opt)) return true;
    tone_ = old;
    return false;
}

bool Word::applyHat(char base, char c, const Options &opt) {
    if (noMark_) return false;
    size_t b = rhymeStart();
    for (size_t i = units_.size(); i-- > b;) {
        Unit &u = units_[i];
        if (u.base != base) continue;
        if (u.mark == M_HAT) {
            u.mark = M_NONE;
            noMark_ = true;
            undone(c, opt);
            return true;
        }
        auto saved = units_;
        u.mark = M_HAT;
        if (base == 'o' && i > b && units_[i - 1].base == 'u') units_[i - 1].mark = M_NONE;
        if (ok(opt)) return true;
        units_ = saved;
    }
    return false;
}

bool Word::applyHook(bool allowBreve, bool allowHorn, bool standalone, char c, const Options &opt) {
    if (noMark_) return false;
    size_t b = rhymeStart(), n = units_.size();
    auto saved = units_;

    if (allowHorn)
        for (size_t i = b; i + 1 < n; i++) {
            Unit &u = units_[i], &o = units_[i + 1];
            if (u.base != 'u' || o.base != 'o') continue;
            if (o.mark == M_HORN) {
                u.mark = o.mark = M_NONE;
                noMark_ = true;
                undone(c, opt);
                return true;
            }
            // thuở, huơ, khuơ: chữ u giữ nguyên khi chưa có gì theo sau
            bool open = i + 2 == n && u.mark == M_NONE &&
                        (b == 0 || (units_[b - 1].base == 'h' &&
                                    (b == 1 || (b == 2 && std::strchr("tk", units_[0].base)))));
            if (!open) u.mark = M_HORN;
            o.mark = M_HORN;
            if (ok(opt)) return true;
            units_ = saved;
        }

    auto target = [&](const Unit &u) -> Mark {
        if (u.base == 'a' && allowBreve) return M_BREVE;
        if ((u.base == 'o' || u.base == 'u') && allowHorn) return M_HORN;
        return M_NONE;
    };
    for (size_t i = b; i < n; i++) {
        Unit &u = units_[i];
        Mark t = target(u);
        if (!t || u.mark != t) continue;
        noMark_ = true;
        if (u.fromW) {                       // ư từ "w" => trả lại đúng chữ w
            u.base = 'w'; u.mark = M_NONE; u.fromW = false;
            wUndone_ = n == 1;
            undone(0, opt);
        } else {
            u.mark = M_NONE;
            undone(c, opt);
        }
        return true;
    }
    // Chọn nguyên âm cho ra vần có thật: cua+w=cưa, hoa+w=hoă, huu+w=hưu
    for (size_t i = b; i < n; i++) {
        Mark t = target(units_[i]);
        if (!t) continue;
        units_[i].mark = t;
        if (match(false)) return true;
        units_ = saved;
    }
    if (!opt.spellCheck)
        for (size_t i = n; i-- > b;)
            if (Mark t = target(units_[i])) { units_[i].mark = t; return true; }

    if (standalone && !hasVowel()) {
        Unit u;
        u.base = 'u'; u.mark = M_HORN; u.upper = isUpper(c); u.fromW = true;
        units_.push_back(u);
        if (ok(opt)) return true;
        units_ = saved;
    }
    return false;
}

bool Word::applyBar(char c, const Options &opt) {
    if (noMark_ || units_.empty()) return false;
    for (auto &u : units_)
        if (u.base == 'd' && u.mark == M_BAR) {
            u.mark = M_NONE;
            noMark_ = true;
            undone(c, opt);
            return true;
        }
    if (!hasVowel()) {                       // đ, đi..., và viết tắt kiểu sđt, đc
        Unit &u = units_.back();
        if (u.base != 'd') return false;
        u.mark = M_BAR;
        return true;
    }
    if (units_[0].base != 'd') return false; // gõ d ở cuối: dand -> đan
    units_[0].mark = M_BAR;
    if (ok(opt)) return true;
    units_[0].mark = M_NONE;
    return false;
}

void Word::feed(char c, const Options &opt) {
    raw_ += c;
    if (wUndone_ && lower(c) == 'w' && units_.size() == 1) {
        appendPlain(c);
        appendPlain(c);
        raw_ = canonicalRaw(opt);
        literal_ = true;
        return;
    }
    wUndone_ = false;
    if (literal_) { appendPlain(c); return; }

    bool done = false;
    char k = lower(c);
    if (opt.method == Method::Vni) {
        switch (k) {
        case '0': case '1': case '2': case '3': case '4': case '5':
            done = applyTone(Tone(k - '0'), c, opt); break;
        case '6':
            for (size_t i = units_.size(); i-- > 0 && !done;)
                if (std::strchr("aeo", units_[i].base)) { done = applyHat(units_[i].base, c, opt); break; }
            break;
        case '7': done = applyHook(false, true, false, c, opt); break;
        case '8': done = applyHook(true, false, false, c, opt); break;
        case '9': done = applyBar(c, opt); break;
        }
    } else {
        switch (k) {
        case 's': done = applyTone(T_SAC, c, opt); break;
        case 'f': done = applyTone(T_HUYEN, c, opt); break;
        case 'r': done = applyTone(T_HOI, c, opt); break;
        case 'x': done = applyTone(T_NGA, c, opt); break;
        case 'j': done = applyTone(T_NANG, c, opt); break;
        case 'z': done = applyTone(T_NONE, c, opt); break;
        case 'a': case 'e': case 'o': done = applyHat(k, c, opt); break;
        case 'w': done = applyHook(true, true, true, c, opt); break;
        case 'd': done = applyBar(c, opt); break;
        case '[': case ']': case '{': case '}': {
            Unit u;
            u.base = (k == '[' || k == '{') ? 'o' : 'u';
            u.mark = M_HORN;
            u.upper = k == '{' || k == '}';
            units_.push_back(u);
            done = true;
            break;
        }
        }
    }
    if (!done) append(c, opt);
}

void Word::backspace(const Options &opt) {
    if (units_.empty()) return;
    if (tonePosition(opt) == int(units_.size()) - 1) tone_ = T_NONE;   // xoá luôn chữ mang dấu
    units_.pop_back();
    if (units_.empty()) { clear(); return; }
    if (!hasVowel()) tone_ = T_NONE;
    literal_ = noMark_ = wUndone_ = false;
    edited_ = hasDiacritics();   // phím gốc không còn khớp nữa, đừng khôi phục
    raw_ = canonicalRaw(opt);
}

}  // namespace vn
