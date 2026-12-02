#include "Reader.h"
#include "Exception.h"

#include <stdexcept>

namespace Lexer {
    bool validSymbol(const std::string&)
    {
        // TODO Reader: Which ordinary and peculiar identifiers are valid?
        throw std::logic_error("Reader identifier recognition is not implemented");
    }

    bool CharSets::is_digit(char)
    {
        // TODO Reader: Which characters are ASCII decimal digits?
        throw std::logic_error("Reader digit recognition is not implemented");
    }

    bool CharSets::is_hex_digit(char)
    {
        // TODO Reader: Which characters are hexadecimal digits?
        throw std::logic_error("Reader hexadecimal digit recognition is not implemented");
    }

    bool CharSets::is_initial(char)
    {
        // TODO Reader: Which characters may begin an identifier?
        throw std::logic_error("Reader identifier character rules are not implemented");
    }

    bool CharSets::is_special_subsequent(char)
    {
        // TODO Reader: Which punctuation may follow an identifier's first character?
        throw std::logic_error("Reader identifier character rules are not implemented");
    }

    bool CharSets::is_peculiar_identifier(char)
    {
        // TODO Reader: Which single special characters are identifiers?
        throw std::logic_error("Reader peculiar identifiers are not implemented");
    }

    bool CharSets::is_delimiter(char)
    {
        // TODO Reader: Which whitespace and punctuation characters delimit tokens?
        throw std::logic_error("Reader delimiter recognition is not implemented");
    }

    bool digit_check(size_t, char)
    {
        // TODO Reader: How should a digit be checked against the selected radix?
        throw std::logic_error("Reader radix digit recognition is not implemented");
    }

    std::optional<std::variant<int, std::pair<int, int>>>
    validNumber(const std::string&)
    {
        // TODO Reader: How should integers and exact rational numbers be distinguished?
        throw std::logic_error("Reader number parsing is not implemented");
    }
}

namespace Reader {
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

    Datum read_datum(CharStream&)
    {
        // TODO Reader: How should atoms, lists, comments, and abbreviations be read?
        throw SchemeException::Reader_Error("Reader implementation is incomplete");
    }
}
