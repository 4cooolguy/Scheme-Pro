#include "Reader.h"
#include "Exception.h"

#include <stdexcept>
#include <vector>
#include <numeric>
#include <cstdlib>
namespace Lexer {
    bool validSymbol(const std::string& symbol)
    {
        if (symbol.empty()) return false;
        if (symbol == "+" || symbol == "-" || symbol == "...") return true;
        if (symbol == ".") return false;
        if (!CharSets::is_initial(symbol[0])) return false;
        for (size_t i = 1; i < symbol.size(); i++) {
            char ch = symbol[i];
            if (!CharSets::is_initial(ch) && !CharSets::is_digit(ch) && !CharSets::is_special_subsequent(ch)) 
                return false;
        }
        return true;
    }

    bool CharSets::is_digit(char ch)
    {
        if ('0' <= ch && ch <= '9') return true;
        return false;
    }

    bool CharSets::is_hex_digit(char ch)
    {
        if (CharSets::is_digit(ch) || ('a' <= ch && ch <= 'f') || ('A' <= ch && ch <= 'F'))
            return true;
        return false;
    }

    bool CharSets::is_initial(char ch)
    {
        if (('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z')) return true;
        switch (ch) 
        {
            case '!': case '$': case '%': case '&': case '*': case '/': case ':':
            case '<': case '>': case '=': case '?': case '^': case '_': case '~':
                return true;
            default:
                return false;
        }
    }

    bool CharSets::is_special_subsequent(char ch)
    {
        if (ch == '+' || ch == '-' || ch == '.' || ch == '@') 
            return true;
        return false;
    }

    bool CharSets::is_peculiar_identifier(char ch)
    {
        if (ch == '+' || ch == '-') return true;
        return false;
    }

    bool CharSets::is_delimiter(char ch)
    {
        if (ch == ' ' || ch == '\t' || ch == '\n' ||
            ch == '\r'|| ch == '\v' || ch == '\f') return true;
        if (ch == '(' || ch == ')') return true;
        if (ch == '\'' ) return true;
        if (ch == '"') return true;
        if (ch == ';') return true;
        return false;
    }

    bool digit_check(size_t radix, char ch)
    {
        switch (radix)
        {
        case 2: return (ch == '1' || ch == '0');
        case 8: return ('0' <= ch && ch <= '7');
        case 10: return CharSets::is_digit(ch);
        case 16: return CharSets::is_hex_digit(ch);
        default: return false;
        }
    }

    std::optional<long long> string_to_int(const std::string& digits, int radix, long long limit)
    {
        if (digits.empty()) return std::nullopt;
        long long ans = 0;
        for (const char ch : digits) {
            if (!digit_check(radix, ch)) return std::nullopt;
            int value = CharSets::is_digit(ch) ? ch - '0' : (ch >= 'a' ? ch - 'a' + 10 : ch - 'A' + 10);
            if (ans > (limit - value) / radix) return std::nullopt;
            ans = ans * radix + value;
        }
        return ans;
    }
    
    std::optional<std::variant<int, std::pair<int, int>>> validNumber(const std::string& number)
    {
        if (number.empty()) return std::nullopt;
        size_t radix = 10;
        size_t i = 0;
        bool neg = false;
        if (number[0] == '#') {
            if (number.size() <= 2) return std::nullopt;
            switch (number[1]) {
                case 'b': radix = 2; break;
                case 'o': radix = 8; break;
                case 'd': radix = 10; break;
                case 'x': radix = 16; break;
                default: return std::nullopt;
            }
            i = 2;
        }
        if (number[i] == '+') i++;
        else if (number[i] == '-') {
            neg = true;
            i++;
        }
        if (number[i] == '+' || number[i] == '-') return std::nullopt;
        if (i == number.size()) return std::nullopt;
        const size_t div = number.find('/');
        if (div != std::string::npos) {
            if (number.find('/', div + 1) != std::string::npos) 
                return std::nullopt;
            const std::string denominator = number.substr(div + 1);
            const std::string numerator = number.substr(i, div - i);
            const auto deno = string_to_int(denominator, radix, 2147483647LL);
            const auto nume = string_to_int(numerator, radix, neg ? 2147483648LL : 2147483647LL);
            if (!deno || !nume || *deno == 0) 
                return std::nullopt;
            auto g = std::gcd(std::abs(*nume), *deno);
            auto n = *nume / g, d = *deno / g;
            if (d == 1) return static_cast<int>(neg ? -n : n);
            return std::make_pair(static_cast<int>(neg ? -n : n), static_cast<int>(d));
        } else {
            const auto value = string_to_int(number.substr(i), radix, neg ? 2147483648LL : 2147483647LL);
            if (!value) return std::nullopt;
            return static_cast<int>(neg ? -*value : *value);
        }
    }
}

namespace Reader {
    namespace {
        void skip(Reader::CharStream& stream) {
            while(stream.peek() != -1) {
                int character = stream.peek();
                if (character == ' ' || character == '\t' || character == '\n' ||
                    character == '\r' || character == '\v' || character == '\f') stream.get();
                else if (character == ';') {
                    while (stream.peek() != -1 && stream.peek() != '\n') stream.get();
                }
                else break;
            }
        }
        std::string read_token(Reader::CharStream& stream) {
            std::string token;
            while(stream.peek() != -1 && !Lexer::CharSets::is_delimiter(static_cast<char>(stream.peek()))) {
                token += static_cast<char>(stream.get());
            }
            return token;
        }
        Datum make_atom(const std::string& token) {
            if (auto num = Lexer::validNumber(token)) {
                int *i = std::get_if<int>(&*num);
                if (i != nullptr) return Datum(new IntegerDatum(*i));
                else return Datum(new RationalNumberDatum(std::get<std::pair<int, int>>(*num)));
            }
            if (Lexer::validSymbol(token)) {
                return Datum(new SymbolDatum(token));
            }
            throw SchemeException::Invalid_Token("无用" + token);
        }
        Datum make_list(std::vector<Datum>& alphas, Datum beta) {
            for (int i = alphas.size() - 1; i >=0; i--) {
                Datum alpha = alphas[i];
                beta = Datum(new PairDatum(std::make_pair(alpha, beta)));
            }
            return beta;
        }
        Datum read_list(Reader::CharStream& stream) {
            std::vector<Datum> alphas;
            while (stream.peek() != -1) {
                skip(stream);
                if (stream.peek() == ')') {
                    stream.get();
                    if (alphas.empty()) return NilAccessor::nil_datum();
                    return make_list(alphas, NilAccessor::nil_datum());
                }
                else if (stream.peek() == '.') {
                    std::string token = read_token(stream);
                    if (token != ".") {
                        alphas.push_back(make_atom(token));
                    } else if (alphas.empty()) {
                        throw SchemeException::Unexpected_Token("点前没元素");
                    } else {
                        Datum beta = read_datum(stream);
                    skip(stream);
                    if (stream.peek() != ')') throw SchemeException::Unexpected_Token("点后只有一个元素");
                    else stream.get();
                    return make_list(alphas, beta);
                    }
                }
                else alphas.push_back(read_datum(stream));
            }
            throw SchemeException::Reading_Error("列表你）呢");
        }
        Datum read_string(Reader::CharStream& stream) {
            std::string S;
            while (1) {
                if(stream.peek() == -1) throw SchemeException::Reading_Error("字符串你下引号呢");
                if(stream.peek() == '\"') {
                    stream.get();
                    return Datum(new StringDatum(S));
                }
                else if(stream.peek() == '\\') {
                    stream.get();
                    switch (stream.peek()) {
                        case 'n': S += '\n'; stream.get(); break;
                        case 't': S += '\t'; stream.get(); break;
                        case '\\': S += '\\'; stream.get(); break;
                        case '\"': S += '\"'; stream.get(); break;
                        default: throw SchemeException::Invalid_Token("不知hev的\\");
                    }
                }
                else S += stream.get();
            }
            return Datum(new StringDatum(S));
        }
        Datum read_as_quote(Reader::CharStream& stream){
            std::vector<Datum> alphas;
            alphas.push_back(Datum(new SymbolDatum("quote")));
            alphas.push_back(read_datum(stream));
            return make_list(alphas, NilAccessor::nil_datum());
        }
        Datum read_char_or_not(Reader::CharStream& stream) {
            if (stream.peek() == '\\') {
                stream.get();
                if (stream.peek() == -1) throw SchemeException::Unexpected_Token("没有字符？");
                char c = static_cast<char>(stream.get());
                if (stream.peek() != -1 && !Lexer::CharSets::is_delimiter(stream.peek())) throw SchemeException::Unexpected_Token("字符？");
                return Datum(new CharacterDatum(c));
            }
            if (stream.peek() == 't' || stream.peek() == 'f') {
                bool b;
                if (stream.peek() == 't') b = true;
                else b = false;
                stream.get();
                if (stream.peek() != -1 && !Lexer::CharSets::is_delimiter(stream.peek())) throw SchemeException::Unexpected_Token("bool类型后多了点东西");
                return Datum(new BooleanDatum(b));
            }
            return make_atom("#" + read_token(stream));
        }
    }
    CharStream::CharStream(std::istream& input) : in_(input) {}

    int CharStream::peek() const
    {
        return in_.peek();
    }

    int CharStream::get()
    {
        const int character = in_.get();
        if (character == '\n') ++line_;
        return character;
    }    
    Datum read_datum(CharStream& stream)
    {
        skip(stream);
        if (stream.peek() == -1) throw SchemeException::Reading_Error("stream怎么空空的");
        switch(stream.peek())
        {
        case '(': stream.get(); return read_list(stream);
        case ')': stream.get(); throw SchemeException::Unexpected_Token("多余）");
        case '"': stream.get(); return read_string(stream);
        case '\'': stream.get(); return read_as_quote(stream);
        case '#': stream.get(); return read_char_or_not(stream);
        default: return make_atom(read_token(stream));
        }
    }
}
