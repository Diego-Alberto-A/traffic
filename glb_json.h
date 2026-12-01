#pragma once
// Small, strict JSON reader used only by the GLB importer. No runtime dependencies.
#include <charconv>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace glb_json {
struct value {
    enum class kind { null, number, boolean, string, array, object } type=kind::null;
    double number=0;
    bool boolean=false;
    std::string string;
    std::vector<value> array;
    std::map<std::string,value> object;

    bool has(const std::string& key) const { return object.contains(key); }
    const value& at(const std::string& key) const {
        auto it=object.find(key);
        if (it==object.end()) throw std::runtime_error("GLB: missing JSON field " + key);
        return it->second;
    }
    const value& at(std::size_t i) const {
        if (type!=kind::array || i>=array.size()) throw std::runtime_error("GLB: array index out of bounds");
        return array[i];
    }
    int integer() const {
        if (type!=kind::number || number<0 || number>2147483647 || std::floor(number)!=number)
            throw std::runtime_error("GLB: expected nonnegative integer");
        return int(number);
    }
    int integer(const std::string& key, int fallback=0) const { return has(key)?at(key).integer():fallback; }
    float real() const {
        float n=float(number);
        if (type!=kind::number || !std::isfinite(n)) throw std::runtime_error("GLB: expected finite float");
        return n;
    }
    std::string text(const std::string& key, std::string fallback={}) const {
        if (!has(key)) return fallback;
        if (at(key).type!=kind::string) throw std::runtime_error("GLB: expected string");
        return at(key).string;
    }
    bool flag(const std::string& key, bool fallback=false) const {
        if (!has(key)) return fallback;
        if (at(key).type!=kind::boolean) throw std::runtime_error("GLB: expected boolean");
        return at(key).boolean;
    }
    const std::vector<value>& list(const std::string& key) const {
        static const std::vector<value> empty;
        if (!has(key)) return empty;
        if (at(key).type!=kind::array) throw std::runtime_error("GLB: expected array " + key);
        return at(key).array;
    }
};

class parser {
    std::string_view input;
    std::size_t pos=0;
    [[noreturn]] void fail() const { throw std::runtime_error("GLB: invalid JSON at byte " + std::to_string(pos)); }
    void whitespace() { while (pos<input.size() && (input[pos]==' '||input[pos]=='\t'||input[pos]=='\r'||input[pos]=='\n')) ++pos; }
    bool take(char c) { whitespace(); if (pos<input.size() && input[pos]==c) { ++pos; return true; } return false; }
    void expect(char c) { if (!take(c)) fail(); }
    std::uint32_t hex4() {
        std::uint32_t n=0;
        for (int i=0; i<4; ++i) {
            if (pos>=input.size()) fail();
            char c=input[pos++];
            int digit=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
            if (digit<0) fail();
            n=n*16+digit;
        }
        return n;
    }
    void utf8(std::string& s, std::uint32_t cp) {
        if (cp<=0x7f) s+=char(cp);
        else if (cp<=0x7ff) { s+=char(0xc0|(cp>>6)); s+=char(0x80|(cp&63)); }
        else if (cp<=0xffff) { s+=char(0xe0|(cp>>12)); s+=char(0x80|((cp>>6)&63)); s+=char(0x80|(cp&63)); }
        else { s+=char(0xf0|(cp>>18)); s+=char(0x80|((cp>>12)&63)); s+=char(0x80|((cp>>6)&63)); s+=char(0x80|(cp&63)); }
    }
    std::string read_string() {
        expect('"');
        std::string s;
        while (pos<input.size()) {
            unsigned char c=input[pos++];
            if (c=='"') return s;
            if (c<32) fail();
            if (c!='\\') { s+=char(c); continue; }
            if (pos>=input.size()) fail();
            char escape=input[pos++];
            switch (escape) {
            case '"': case '\\': case '/': s+=escape; break;
            case 'b': s+='\b'; break; case 'f': s+='\f'; break;
            case 'n': s+='\n'; break; case 'r': s+='\r'; break; case 't': s+='\t'; break;
            case 'u': {
                auto cp=hex4();
                if (cp>=0xd800 && cp<=0xdbff) {
                    if (pos+2>input.size() || input[pos++]!='\\' || input[pos++]!='u') fail();
                    auto low=hex4();
                    if (low<0xdc00||low>0xdfff) fail();
                    cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);
                } else if (cp>=0xdc00 && cp<=0xdfff) fail();
                utf8(s,cp); break;
            }
            default: fail();
            }
        }
        fail();
    }
    value read(int depth) {
        if (depth>128) fail();
        whitespace();
        if (pos>=input.size()) fail();
        value v;
        if (input[pos]=='{') {
            v.type=value::kind::object; ++pos;
            if (take('}')) return v;
            do {
                auto key=read_string(); expect(':');
                if (!v.object.emplace(key,read(depth+1)).second) fail();
            } while (take(','));
            expect('}'); return v;
        }
        if (input[pos]=='[') {
            v.type=value::kind::array; ++pos;
            if (take(']')) return v;
            do { v.array.push_back(read(depth+1)); } while (take(','));
            expect(']'); return v;
        }
        if (input[pos]=='"') { v.type=value::kind::string; v.string=read_string(); return v; }
        for (auto literal : {std::string_view("true"),std::string_view("false"),std::string_view("null")}) {
            if (input.substr(pos,literal.size())==literal) {
                pos+=literal.size();
                if (literal!="null") { v.type=value::kind::boolean; v.boolean=literal=="true"; }
                return v;
            }
        }
        const auto start=pos;
        if (input[pos]=='-') ++pos;
        if (pos>=input.size() || input[pos]<'0'||input[pos]>'9') fail();
        if (input[pos]=='0') ++pos;
        else while (pos<input.size() && input[pos]>='0' && input[pos]<='9') ++pos;
        if (pos<input.size() && input[pos]=='.') {
            ++pos; auto first=pos;
            while (pos<input.size() && input[pos]>='0'&&input[pos]<='9') ++pos;
            if (first==pos) fail();
        }
        if (pos<input.size() && (input[pos]=='e'||input[pos]=='E')) {
            ++pos;
            if (pos<input.size() && (input[pos]=='+'||input[pos]=='-')) ++pos;
            auto first=pos;
            while (pos<input.size() && input[pos]>='0'&&input[pos]<='9') ++pos;
            if (first==pos) fail();
        }
        auto result=std::from_chars(input.data()+start,input.data()+pos,v.number);
        if (result.ec!=std::errc{} || result.ptr!=input.data()+pos || !std::isfinite(v.number)) fail();
        v.type=value::kind::number; return v;
    }
public:
    explicit parser(std::string_view text):input(text) {}
    value parse() { auto v=read(0); whitespace(); if (pos!=input.size()) fail(); return v; }
};
} // namespace glb_json
