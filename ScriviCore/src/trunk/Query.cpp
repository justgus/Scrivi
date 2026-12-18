// [SP-295] T-0902: see Query.hpp.
#include "trunk/Query.hpp"
#include "trunk/Unicode.hpp"

namespace scrivi::trunk {
namespace {

bool isSpace(char32_t c) { return isSpaceChar(c); }

struct Parser {
    std::u32string q;
    std::vector<std::size_t> bytes;   // code point i starts at bytes[i]; bytes[q.size()] is the end
    std::size_t i = 0;
    QueryError err;
    bool failed = false;

    explicit Parser(const std::string& s) : q(decodeUtf8(s)) {
        std::size_t b = 0;
        for (char32_t c : q) {
            bytes.push_back(b);
            b += c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
        }
        bytes.push_back(b);
    }

    bool fail(std::size_t at, std::string message) {
        if (!failed) { failed = true; err = {std::move(message), bytes[at], at}; }
        return false;
    }
    void skipSpace() { while (i < q.size() && isSpace(q[i])) ++i; }
    bool atEnd() { skipSpace(); return i >= q.size(); }

    // The bare token at i (up to space, a parenthesis or a quote), without consuming it.
    std::u32string peekBare() {
        std::size_t j = i;
        while (j < q.size() && !isSpace(q[j]) && q[j] != U'(' && q[j] != U')' && q[j] != U'"' && q[j] != U'“') {
            if (q[j] == U'\\' && j + 1 < q.size()) ++j;
            ++j;
        }
        return q.substr(i, j - i);
    }
    bool atOperator(const char32_t* op) {
        skipSpace();
        return peekBare() == op;
    }

    bool parseOr(QueryNode& out) {
        QueryNode first;
        if (!parseAnd(first)) return false;
        if (!atOperator(U"OR")) { out = std::move(first); return true; }
        out = {QueryNode::Kind::any, {}, {}, first.offsetUtf8};
        out.kids.push_back(std::move(first));
        while (atOperator(U"OR")) {
            const std::size_t at = i;
            i += 2;
            if (atEnd() || q[i] == U')') return fail(at, "Expected a word or a phrase after OR");
            QueryNode next;
            if (!parseAnd(next)) return false;
            out.kids.push_back(std::move(next));
        }
        return true;
    }

    bool parseAnd(QueryNode& out) {
        QueryNode first;
        if (!parseNot(first)) return false;
        std::vector<QueryNode> kids;
        kids.push_back(std::move(first));
        while (!atEnd() && q[i] != U')' && !atOperator(U"OR")) {
            if (atOperator(U"AND")) {
                const std::size_t at = i;
                i += 3;
                if (atEnd() || q[i] == U')' || atOperator(U"OR") || atOperator(U"AND")) {
                    return fail(at, "Expected a word or a phrase after AND");
                }
            }
            QueryNode next;
            if (!parseNot(next)) return false;
            kids.push_back(std::move(next));
        }
        if (kids.size() == 1) { out = std::move(kids.front()); return true; }
        out = {QueryNode::Kind::all, {}, std::move(kids), 0};
        out.offsetUtf8 = out.kids.front().offsetUtf8;
        return true;
    }

    bool parseNot(QueryNode& out) {
        skipSpace();
        if (atOperator(U"NOT")) {
            const std::size_t at = i;
            i += 3;
            if (atEnd() || q[i] == U')' || atOperator(U"AND") || atOperator(U"OR")) {
                return fail(at, "Expected a word or a phrase after NOT");
            }
            QueryNode kid;
            if (!parseNot(kid)) return false;
            out = {QueryNode::Kind::none, {}, {}, bytes[at]};
            out.kids.push_back(std::move(kid));
            return true;
        }
        return parsePrimary(out);
    }

    bool parsePrimary(QueryNode& out) {
        if (atEnd()) return fail(i, "Expected a word or a phrase");
        const std::size_t at = i;
        const char32_t c = q[i];
        if (c == U'(') {
            ++i;
            if (atEnd()) return fail(at, "This parenthesis is never closed");
            if (q[i] == U')') return fail(at, "Empty parentheses");
            if (!parseOr(out)) return false;
            if (atEnd() || q[i] != U')') return fail(at, "This parenthesis is never closed");
            ++i;
            return true;
        }
        if (c == U')') return fail(at, "This parenthesis was never opened");
        if (c == U'"' || c == U'“') return parsePhrase(out);
        if (c == U'”') return fail(at, "A closing quote with no opening one");
        if (atOperator(U"AND") || atOperator(U"OR")) {
            return fail(at, "Expected a word or a phrase before " + encodeUtf8(peekBare()));
        }
        return parseWord(out);
    }

    bool parsePhrase(QueryNode& out) {
        const std::size_t at = i;
        const char32_t close = q[i] == U'"' ? U'"' : U'”';
        ++i;
        std::u32string text;
        while (i < q.size() && q[i] != close) {
            if (q[i] == U'\\' && i + 1 < q.size()) {
                const char32_t n = q[i + 1];
                if (n == U'"' || n == U'”' || n == U'\\') { text += n; i += 2; continue; }
            }
            text += q[i++];
        }
        if (i >= q.size()) return fail(at, "This quote is never closed");
        ++i;
        bool any = false;
        for (char32_t c : text) any = any || !isSpace(c);
        if (!any) return fail(at, "Empty phrase");
        out = {QueryNode::Kind::phrase, std::move(text), {}, bytes[at]};
        return true;
    }

    bool parseWord(QueryNode& out) {
        const std::size_t at = i;
        std::u32string pattern, plain;   // plain: the pattern with each wildcard as a letter, to check it is ONE word
        while (i < q.size() && !isSpace(q[i]) && q[i] != U'(' && q[i] != U')' && q[i] != U'"' && q[i] != U'“' &&
               q[i] != U'”') {
            char32_t c = q[i];
            if (c == U'\\') {
                if (i + 1 >= q.size()) return fail(i, "A backslash with nothing after it");
                const char32_t n = q[i + 1];
                if (n != U'?' && n != U'*' && n != U'\\') return fail(i, "Only \\?, \\* and \\\\ are escapes outside quotes");
                pattern += n; plain += n; i += 2;
                continue;
            }
            if (c == U'?') { pattern += kAnyOne; plain += U'x'; ++i; continue; }
            if (c == U'*') { pattern += kAnyRun; plain += U'x'; ++i; continue; }
            pattern += c; plain += c; ++i;
        }
        const std::string utf8 = encodeUtf8(plain);
        const auto spans = words(utf8);
        if (spans.size() != 1 || spans.front().begin != 0 || spans.front().end != utf8.size()) {
            return fail(at, "Punctuation outside quotes is not searched: put “" + encodeUtf8(q.substr(at, i - at)) +
                                "” in quotes, or leave the punctuation out");
        }
        bool literal = false;
        for (char32_t c : pattern) literal = literal || (c != kAnyOne && c != kAnyRun);
        if (!literal) return fail(at, "A wildcard needs at least one letter or digit beside it");
        out = {QueryNode::Kind::word, std::move(pattern), {}, bytes[at]};
        return true;
    }
};

bool hasPositive(const QueryNode& n, bool negated) {
    switch (n.kind) {
        case QueryNode::Kind::word:
        case QueryNode::Kind::phrase: return !negated;
        case QueryNode::Kind::none: return hasPositive(n.kids.front(), !negated);
        default:
            for (const auto& k : n.kids) if (hasPositive(k, negated)) return true;
            return false;
    }
}

}  // namespace

ParsedQuery parseQuery(const std::string& query) {
    Parser p(query);
    ParsedQuery out;
    if (p.atEnd()) {
        out.error = {"Type a word or a phrase", 0, 0};
        return out;
    }
    QueryNode root;
    if (p.parseOr(root) && !p.atEnd()) {
        p.fail(p.i, p.q[p.i] == U')' ? "This parenthesis was never opened" : "Unexpected text");
    }
    if (p.failed) { out.error = p.err; return out; }
    if (!hasPositive(root, false)) {
        out.error = {"A search needs a word or a phrase that is not under NOT", 0, 0};
        return out;
    }
    out.ok = true;
    out.root = std::move(root);
    return out;
}

std::u32string patternKey(const std::u32string& pattern, bool matchCase) {
    std::u32string n = nfc(pattern);
    return matchCase ? n : nfc(caseFold(n));
}

bool hasWildcard(const std::u32string& pattern) {
    for (char32_t c : pattern) if (c == kAnyOne || c == kAnyRun) return true;
    return false;
}

bool patternMatches(const std::u32string& p, const std::u32string& s) {
    std::size_t pi = 0, si = 0, star = std::u32string::npos, mark = 0;
    while (si < s.size()) {
        if (pi < p.size() && (p[pi] == kAnyOne || p[pi] == s[si])) { ++pi; ++si; }
        else if (pi < p.size() && p[pi] == kAnyRun) { star = pi++; mark = si; }
        else if (star != std::u32string::npos) { pi = star + 1; si = ++mark; }
        else return false;
    }
    while (pi < p.size() && p[pi] == kAnyRun) ++pi;
    return pi == p.size();
}

std::u32string phraseKey(std::u32string_view phrase, bool matchCase) {
    std::u32string n = nfc(phrase);
    if (!matchCase) n = nfc(caseFold(n));
    std::u32string out;
    for (char32_t c : n) {
        if (isSpace(c)) { if (!out.empty() && out.back() != U' ') out += U' '; }
        else out += c;
    }
    if (!out.empty() && out.back() == U' ') out.pop_back();
    return out;
}

}  // namespace scrivi::trunk
