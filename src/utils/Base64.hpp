#pragma once
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace MeowTV
{
    class Base64
    {
    public:
        static std::string Encode(std::string_view input)
        {
            static constexpr std::string_view Alphabet =
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                "abcdefghijklmnopqrstuvwxyz"
                "0123456789+/";

            std::string output;
            output.reserve(((input.size() + 2) / 3) * 4);

            std::uint32_t buffer = 0;
            int bits = 0;

            for (const unsigned char character : input)
            {
                buffer = (buffer << 8) | character;
                bits += 8;

                while (bits >= 6)
                {
                    bits -= 6;

                    output.push_back(Alphabet[(buffer >> bits) & 0x3F]);
                }
            }

            if (bits > 0)
            {
                buffer <<= 6 - bits;
                output.push_back(Alphabet[buffer & 0x3F]);
            }

            while (output.size() % 4 != 0)
                output.push_back('=');

            return output;
        }

        static std::optional<std::string> Decode(std::string_view input)
        {
            std::string output;
            output.reserve((input.size() / 4) * 3);

            std::uint32_t buffer = 0;
            int bits = 0;

            std::size_t encodedCharacters = 0;
            std::size_t padding = 0;

            bool paddingStarted = false;

            for (const unsigned char character : input)
            {
                if (std::isspace(character) != 0)
                    continue;

                if (character == '=')
                {
                    paddingStarted = true;
                    ++padding;

                    if (padding > 2)
                        return std::nullopt;

                    continue;
                }

                if (paddingStarted)
                    return std::nullopt;

                const int value = DecodeValue(character);

                if (value < 0)
                    return std::nullopt;

                ++encodedCharacters;

                buffer = (buffer << 6) | static_cast<std::uint32_t>(value);

                bits += 6;

                if (bits >= 8)
                {
                    bits -= 8;

                    output.push_back(static_cast<char>((buffer >> bits) & 0xFF));
                }
            }

            const auto totalCharacters = encodedCharacters + padding;

            if (totalCharacters == 0)
                return std::string{};

            if (totalCharacters % 4 != 0 ||
                encodedCharacters % 4 == 1)
            {
                return std::nullopt;
            }

            // This decoder is used for provider text fields. Accept a decoded
            // value only when it is valid readable UTF-8; otherwise callers
            // can preserve the original input as plain text.
            if (!IsReadableText(output))
                return std::nullopt;

            return output;
        }

    private:
        static bool IsReadableText(std::string_view text)
        {
            std::size_t index = 0;

            while (index < text.size())
            {
                const auto first = static_cast<unsigned char>(text[index]);

                std::uint32_t codePoint = 0;
                std::size_t continuationCount = 0;

                if (first <= 0x7F)
                {
                    codePoint = first;
                }
                else if (first >= 0xC2 && first <= 0xDF)
                {
                    codePoint = first & 0x1F;
                    continuationCount = 1;
                }
                else if (first >= 0xE0 && first <= 0xEF)
                {
                    codePoint = first & 0x0F;
                    continuationCount = 2;
                }
                else if (first >= 0xF0 && first <= 0xF4)
                {
                    codePoint = first & 0x07;
                    continuationCount = 3;
                }
                else
                {
                    return false;
                }

                if (index + continuationCount >= text.size() &&
                    continuationCount != 0)
                {
                    return false;
                }

                for (std::size_t offset = 1; offset <= continuationCount; ++offset)
                {
                    const auto continuation = static_cast<unsigned char>(text[index + offset]);

                    if ((continuation & 0xC0) != 0x80)
                        return false;

                    codePoint = (codePoint << 6) | (continuation & 0x3F);
                }

                // Reject overlong UTF-8, surrogate code points and values
                // beyond the Unicode range.
                if ((continuationCount == 1 && codePoint < 0x80) ||
                    (continuationCount == 2 && codePoint < 0x800) ||
                    (continuationCount == 3 && codePoint < 0x10000) ||
                    (codePoint >= 0xD800 && codePoint <= 0xDFFF) ||
                    codePoint > 0x10FFFF)
                {
                    return false;
                }

                // Permit common description whitespace, but reject binary
                // control characters and the C1 control range.
                if ((codePoint < 0x20 &&
                     codePoint != '\t' &&
                     codePoint != '\n' &&
                     codePoint != '\r') ||
                    (codePoint >= 0x7F && codePoint <= 0x9F))
                {
                    return false;
                }

                index += continuationCount + 1;
            }

            return true;
        }

        static int DecodeValue(unsigned char character)
        {
            if (character >= 'A' && character <= 'Z')
            {
                return character - 'A';
            }

            if (character >= 'a' && character <= 'z')
            {
                return character - 'a' + 26;
            }

            if (character >= '0' && character <= '9')
            {
                return character - '0' + 52;
            }

            // Also accept URL-safe Base64.
            if (character == '+' || character == '-')
            {
                return 62;
            }

            if (character == '/' || character == '_')
            {
                return 63;
            }

            return -1;
        }
    };
}