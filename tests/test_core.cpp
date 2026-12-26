// Test lõi: ./test_core [từ_điển_tiếng_Việt] [từ_điển_tiếng_Anh]
#include "../src/vnword.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
using namespace vn;

static int fails = 0, total = 0;

// '<' = BackSpace, ' ' = hết từ
static std::string type(const std::string &keys, const Options &o) {
    Word w; std::string out;
    auto end = [&] { out += w.shouldRestore(o) ? w.raw() : toUtf8(w.display(o)); w.clear(); };
    for (char c : keys) {
        if (c == '<') w.backspace(o);
        else if (Word::accepts(char32_t(c), o)) w.feed(c, o);
        else { end(); out += c; }
    }
    end();
    return out;
}
static void eq(const std::string &keys, const std::string &want, const Options &o = {}) {
    total++;
    auto got = type(keys, o);
    if (got != want) { fails++; printf("FAIL  %-14s => %-12s  mong đợi %s\n", keys.c_str(), got.c_str(), want.c_str()); }
}

// Tách âm tiết thành chữ + dấu để sinh lại phím gõ.
struct Ch { char base; int mark; int tone; };  // mark: 1 mũ 2 trăng 3 móc 4 đ
static std::map<char32_t, Ch> table() {
    std::map<char32_t, Ch> m;
    const char *rows[] = {"aáàảãạ","ăắằẳẵặ","âấầẩẫậ","eéèẻẽẹ","êếềểễệ","iíìỉĩị","oóòỏõọ","ôốồổỗộ","ơớờởỡợ","uúùủũụ","ưứừửữự","yýỳỷỹỵ"};
    const char base[] = "aaaeeiooouuy"; const int mark[] = {0,2,1,0,1,0,0,1,3,0,3,0};
    for (int r = 0; r < 12; r++) { auto s = fromUtf8(rows[r]); for (int t = 0; t < 6; t++) m[s[t]] = {base[r], mark[r], t}; }
    for (char c = 'a'; c <= 'z'; c++) if (!m.count(c)) m[c] = {c, 0, 0};
    m[U'đ'] = {'d', 4, 0};
    return m;
}

int main(int argc, char **argv) {
    Options t;                                   // Telex mặc định
    // gõ cơ bản
    eq("tieengs vieetj", "tiếng việt"); eq("vietej", "việt"); eq("vieetj", "việt"); eq("tieesng", "tiếng");
    eq("Vieetj Nam", "Việt Nam"); eq("VIEETJ", "VIỆT"); eq("DDAF", "ĐÀ"); eq("Ddaf", "Đà"); eq("dDaf", "đà");
    eq("dduwowngf", "đường"); eq("dduowngf", "đường"); eq("duongdwf", "đường"); eq("nguowif", "người"); eq("nguwowif", "người");
    eq("nguoiwf", "người"); eq("nguwoif", "người"); eq("tuowir", "tưởi"); eq("ruwowuj", "rượu"); eq("ruouwj", "rượu"); eq("huouw", "hươu");
    eq("dand", "đan"); eq("toio", "tôi"); eq("dadudd", "daudd");
    eq("w", "ư"); eq("tw", "tư"); eq("nhw", "như"); eq("chwa", "chưa"); eq("cuwsa", "cứa"); eq("cuawr", "cửa"); eq("muaw", "mưa");
    eq("huuw", "hưu"); eq("luwu", "lưu"); eq("hoawcj", "hoặc"); eq("ngoawnf", "ngoằn"); eq("xoawn", "xoăn");
    eq("thuowr", "thuở"); eq("thuowngf", "thường"); eq("huow", "huơ"); eq("huowng", "hương"); eq("khuowng", "khương"); eq("quowr", "quở"); eq("quaanf", "quần");
    eq("giengs", "giéng"); eq("gieengs", "giếng"); eq("gieets", "giết"); eq("gif", "gì"); eq("gias", "giá"); eq("giuwx", "giữ"); eq("ginf", "gìn"); eq("gioongs", "giống");
    eq("quys", "quý"); eq("quyeenr", "quyển"); eq("quyts", "quýt"); eq("quynhf", "quỳnh"); eq("quaf", "quà"); eq("quoocs", "quốc"); eq("quys", "quý");
    // đặt dấu cũ / mới
    eq("hoaf", "hòa"); eq("thuys", "thúy"); eq("khoer", "khỏe"); eq("toans", "toán"); eq("huynhf", "huỳnh"); eq("ngoaif", "ngoài"); eq("khuyru", "khuỷu"); eq("khuya", "khuya");
    Options n = t; n.modernTone = true;
    eq("hoaf", "hoà", n); eq("thuys", "thuý", n); eq("khoer", "khoẻ", n); eq("toans", "toán", n); eq("muaf", "mùa", n); eq("cuar", "của", n);
    eq("mias", "mía"); eq("muar", "mủa"); eq("nghiax", "nghĩa"); eq("ddaauf", "đầu"); eq("xoongf", "xồng"); eq("xooong", "xoong"); eq("mooocs", "moóc"); eq("ddawks", "đắk");
    // gõ lặp để huỷ dấu
    eq("aaa", "aa"); eq("ass", "as"); eq("ddd", "dd"); eq("ww", "w"); eq("www", "www"); eq("www.", "www."); eq("tww", "tw"); eq("uww", "uw"); eq("ooo", "oo");
    eq("asss", "ass"); eq("dataa", "data"); eq("offf", "off"); eq("asz", "a"); eq("asf", "à"); eq("aw", "ă"); eq("aaw", "ă"); eq("awa", "â"); eq("owo", "ô"); eq("uowoi", "uôi");
    // viết tắt
    eq("ddc", "đc"); eq("sddt", "sđt"); eq("DDH", "ĐH"); eq("ddcs", "đcs"); eq("ddkm", "đkm");
    // chữ tiếng Anh trả lại phím gốc
    for (const char *w : {"windows", "win", "text", "file", "google", "chrome", "address", "add", "class", "server", "download",
                          "book", "good", "tool", "software", "hardware", "docker", "kernel", "github", "terminal", "python", "server", "request", "response",
                          "next", "express", "user", "system", "process", "window", "network", "web", "task", "facebook", "status", "stress", "Windows", "README"})
        eq(w, w);
    // BackSpace
    eq("tieengs<", "tiến"); eq("toans<", "tóa"); eq("vieetjx<<", "vieet"); eq("passsword", "password"); eq("tee<<text", "text"); eq("nguowif<i", "người"); eq("hoanf<", "hòa"); eq("vieetjx<<<<<tj", "vịt"); eq("ass<s", "á"); eq("a<", ""); eq("tieens<<ms", "tím"); eq("tieens<<", "ti"); eq("vieetjj<", "viêt");
    eq("nguowif<", "ngườ");
    // VNI
    Options v; v.method = Method::Vni;
    eq("tie6ng1 vie6t5", "tiếng việt", v); eq("viet65", "việt", v); eq("d9u7o7ng2", "đường", v); eq("duong972", "đường", v); eq("a8n", "ăn", v); eq("a11", "a1", v); eq("a66", "a6", v);
    eq("nguoi72", "người", v); eq("hoa2", "hòa", v); eq("2026", "2026", v); eq("w", "w", v); eq("mua7", "mưa", v); eq("hoa8c5", "hoặc", v); eq("a15", "ạ", v); eq("a10", "a", v); eq("vietj", "vietj", v);
    // tuỳ chọn khác
    Options b; b.brackets = true; eq("t[i", "tơi", b); eq("[", "ơ", b); eq("ng][if", "người", b); eq("[", "[");
    Options f; f.spellCheck = false; eq("cleer", "clể", f); eq("ass", "as", f);

    // Mọi âm tiết trong từ điển, nhiều thứ tự gõ.
    if (argc > 1) {
        auto tb = table(); std::ifstream in(argv[1]); std::string line; int words = 0, bad = 0;
        while (std::getline(in, line)) {
            line = line.substr(0, line.find('/')); auto s = fromUtf8(line);
            if (s.empty()) continue;
            bool skip = false; for (auto c : s) if (!tb.count(c)) skip = true;
            if (skip || line == "palăng") continue;
            std::string kA, kB, kC, tail, vA, vC, vtail; int tone = 0; const char *tk = " sfrxj";
            Ch prev{0, 0, 0};
            for (auto c : s) {
                Ch h = tb[c]; char mk[] = {0, h.base, 'w', 'w', 'd'}; char mv[] = {0, '6', '8', '7', '9'};
                kA += h.base; kB += h.base; kC += h.base; vA += h.base; vC += h.base;
                if (h.base == 'o' && !h.mark && prev.base == 'o' && !prev.mark) { kA += 'o'; kB += 'o'; kC += 'o'; }  // xooong
                prev = h;
                if (h.mark) { kA += mk[h.mark]; kB += mk[h.mark]; vA += mv[h.mark];
                    if (h.mark == 3 && tail.find('w') != std::string::npos) ; else { tail += mk[h.mark]; vtail += mv[h.mark]; } }
                if (h.tone) { tone = h.tone; kB += tk[tone]; }
            }
            if (tone) { kA += tk[tone]; tail += tk[tone]; vA += char('0' + tone); vtail += char('0' + tone); }
            kC += tail; vC += vtail; words++;
            // chuẩn hoá vị trí dấu: chấp nhận kiểu cũ hoặc mới
            auto good = [&](const std::string &k, Options o) { o.modernTone = false; if (type(k, o) == line) return true; o.modernTone = true; return type(k, o) == line; };
            struct { const char *name; std::string k; Options o; } runs[] = {{"dấu ngay", kA, t}, {"thanh ngay", kB, t}, {"dấu cuối", kC, t}, {"VNI", vA, v}, {"VNI cuối", vC, v}};
            for (auto &r : runs) { total++; if (!good(r.k, r.o)) { fails++; if (++bad <= 60) printf("DICT  %-10s %-10s => %-10s mong đợi %s\n", r.name, r.k.c_str(), type(r.k, r.o).c_str(), line.c_str()); } }
        }
        printf("từ điển: %d âm tiết, %d lần gõ sai\n", words, bad);
    }
    if (argc > 2) {
        std::ifstream in(argv[2]); std::string w; int c = 0, changed = 0; std::string ex;
        while (std::getline(in, w)) {
            if (w.size() < 4 || !std::all_of(w.begin(), w.end(), [](char ch) { return ch >= 'a' && ch <= 'z'; })) continue;
            c++; if (type(w, t) != w) { if (++changed % 400 == 0) ex += w + "→" + type(w, t) + " "; }
        }
        printf("tiếng Anh: %d từ, %d từ bị đổi (%.1f%%) vd: %s\n", c, changed, 100.0 * changed / c, ex.c_str());
    }
    printf("%d/%d đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
