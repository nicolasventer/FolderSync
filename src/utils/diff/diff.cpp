#include "diff.hpp"
#include "diff-match-patch/diff_match_patch.h"
#include <cstddef>
#include <list>
#include <string>
#include <unordered_map>
#include <vector>

namespace utils::diff
{
	namespace
	{
		bool isWordChar(char character)
		{
			return ((character >= 'A') && (character <= 'Z')) || ((character >= 'a') && (character <= 'z'))
				|| ((character >= '0') && (character <= '9'));
		}

		std::vector<std::string> tokenize(const std::string& str)
		{
			std::vector<std::string> tokens;
			size_t index = 0;
			while (index < str.size())
			{
				if (isWordChar(str[index]))
				{
					const size_t start = index;
					while ((index < str.size()) && isWordChar(str[index])) ++index;
					tokens.emplace_back(str.substr(start, index - start));
				}
				else
				{
					tokens.emplace_back(1, str[index]);
					++index;
				}
			}
			return tokens;
		}

		struct TokenCodec
		{
			std::unordered_map<std::string, wchar_t> codeByToken;
			std::vector<std::string> tokenByCode;

			wchar_t encode(const std::string& token)
			{
				const auto it = codeByToken.find(token);
				if (it != codeByToken.end()) return it->second;
				const auto code = static_cast<wchar_t>(tokenByCode.size());
				codeByToken.emplace(token, code);
				tokenByCode.push_back(token);
				return code;
			}

			[[nodiscard]] std::string decode(const std::wstring& encoded) const
			{
				std::string result;
				for (const wchar_t code : encoded) result += tokenByCode[static_cast<size_t>(code)];
				return result;
			}
		};

		std::wstring encodeTokens(const std::vector<std::string>& tokens, TokenCodec& codec)
		{
			std::wstring encoded;
			encoded.reserve(tokens.size());
			for (const auto& token : tokens) encoded.push_back(codec.encode(token));
			return encoded;
		}

		std::string maskUnmatchedText(std::string text)
		{
			for (char& character : text)
				if (isWordChar(character)) character = 'X';
			return text;
		}

		std::string renderUnmatched(const std::string& left, const std::string& right)
		{
			if (left.empty()) return maskUnmatchedText(right);
			if (right.empty()) return maskUnmatchedText(left);

			const size_t length = (left.size() > right.size()) ? left.size() : right.size();
			std::string result;
			result.reserve(length);
			for (size_t index = 0; index < length; ++index)
			{
				const bool hasLeft = index < left.size();
				const bool hasRight = index < right.size();
				if (hasLeft && hasRight)
				{
					if (!isWordChar(left[index]) && (left[index] == right[index])) result.push_back(left[index]);
					else result.push_back('X');
				}
				else
				{
					const char character = hasLeft ? left[index] : right[index];
					result.push_back(isWordChar(character) ? 'X' : character);
				}
			}
			return result;
		}

		std::string combineTwo(const std::string& left, const std::string& right)
		{
			if (left == right) return left;

			TokenCodec codec;
			const std::wstring encodedLeft = encodeTokens(tokenize(left), codec);
			const std::wstring encodedRight = encodeTokens(tokenize(right), codec);

			diff_match_patch dmp;
			const std::list<Diff> diffs = dmp.diff_main(encodedLeft, encodedRight, false);

			std::string result;
			std::string unmatchedLeft;
			std::string unmatchedRight;
			const auto flushUnmatched = [&]()
			{
				if (unmatchedLeft.empty() && unmatchedRight.empty()) return;
				result += renderUnmatched(unmatchedLeft, unmatchedRight);
				unmatchedLeft.clear();
				unmatchedRight.clear();
			};

			for (const auto& diff : diffs)
			{
				switch (diff.operation)
				{
				case EQUAL:
					flushUnmatched();
					result += codec.decode(diff.text);
					break;
				case DELETE: unmatchedLeft += codec.decode(diff.text); break;
				case INSERT: unmatchedRight += codec.decode(diff.text); break;
				}
			}
			flushUnmatched();
			return result;
		}
	} // namespace

	std::string combineCommon(const std::vector<std::string>& strings)
	{
		if (strings.empty()) return "";
		std::string combined = strings.front();
		for (size_t index = 1; index < strings.size(); ++index) combined = combineTwo(combined, strings[index]);
		return combined;
	}
} // namespace utils::diff
