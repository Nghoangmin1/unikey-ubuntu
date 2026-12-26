// Lõi xử lý tiếng Việt kiểu UniKey. Không phụ thuộc IBus để test độc lập được.
#pragma once
#include <string>
#include <vector>

namespace vn {

enum class Method { Telex, Vni };
enum Mark : unsigned char { M_NONE, M_HAT /* â ê ô */, M_BREVE /* ă */, M_HORN /* ơ ư */, M_BAR /* đ */ };
enum Tone : unsigned char { T_NONE, T_SAC, T_HUYEN, T_HOI, T_NGA, T_NANG };

struct Options {
    Method method = Method::Telex;
    bool spellCheck = true;    // chỉ bỏ dấu khi chữ có thể là âm tiết tiếng Việt
    bool autoRestore = true;   // hết từ mà sai chính tả thì trả lại phím gốc
    bool modernTone = false;   // false: hòa, thúy (mặc định UniKey) - true: hoà, thuý
    bool brackets = false;     // Telex: [ ] { } -> ơ ư Ơ Ư
};

struct Unit {
    char base = 0;       // ký tự ASCII thường
    Mark mark = M_NONE;
    bool upper = false;
    bool fromW = false;  // "ư" sinh ra từ phím w đứng một mình
    bool operator==(const Unit &o) const { return base == o.base && mark == o.mark && upper == o.upper; }
};

class Word {
public:
    // Phím c có thuộc về từ đang gõ không (ngược lại là ký tự ngắt từ).
    static bool accepts(char32_t c, const Options &opt);

    void feed(char c, const Options &opt);
    void backspace(const Options &opt);
    void clear() { *this = Word(); }
    bool empty() const { return units_.empty(); }

    std::u32string display(const Options &opt) const;
    const std::string &raw() const { return raw_; }

    // Gọi khi hết từ: true nếu nên thay chữ đang hiện bằng raw().
    bool shouldRestore(const Options &opt) const;

private:
    struct Split { size_t vowel; };   // vị trí bắt đầu của vần

    std::vector<Unit> units_;
    Tone tone_ = T_NONE;
    std::string raw_;
    bool literal_ = false;   // không bỏ dấu nữa cho tới hết từ
    bool noMark_ = false;    // vừa huỷ dấu mũ/móc: không thêm mũ/móc nữa
    bool edited_ = false;    // đã BackSpace trong lúc từ có dấu
    bool wUndone_ = false;   // "ww" -> "w", để "www" ra đúng "www"

    bool match(bool exact) const;
    bool ok(const Options &opt) const { return !opt.spellCheck || match(false); }
    size_t rhymeStart() const;
    bool hasVowel() const;
    bool hasDiacritics() const;
    int tonePosition(const Options &opt) const;
    std::string canonicalRaw(const Options &opt) const;

    void append(char c, const Options &opt);
    void appendPlain(char c);
    void undone(char c, const Options &opt);
    bool applyTone(Tone t, char c, const Options &opt);
    bool applyHat(char base, char c, const Options &opt);
    bool applyHook(bool allowBreve, bool allowHorn, bool standalone, char c, const Options &opt);
    bool applyBar(char c, const Options &opt);
};

std::string toUtf8(const std::u32string &s);
std::u32string fromUtf8(const std::string &s);

}  // namespace vn
