#include "ReaderText.hpp"

#include "manuscript/ManuscriptDocx.hpp"

#include <algorithm>
#include <map>
#include <set>

namespace scrivi::markdown {
namespace {

struct Range { int location; int length; };

// `MarkdownEmphasis.blocks(of:)`: maximal runs of non-blank lines (a blank line holds only spaces and tabs).
std::vector<Range> blocks(UnitsView u)
{
    std::vector<Range> out;
    const int n = static_cast<int>(u.size());
    int i = 0, start = -1;
    while (i < n) {
        int j = i;
        while (j < n && u[static_cast<std::size_t>(j)] != u'\n') { ++j; }
        bool blank = true;
        for (int k = i; k < j; ++k) {
            const char16_t c = u[static_cast<std::size_t>(k)];
            if (c != u' ' && c != u'\t') { blank = false; break; }
        }
        if (blank) {
            if (start >= 0) { out.push_back({start, i - start}); start = -1; }
        } else if (start < 0) {
            start = i;
        }
        i = std::min(j + 1, n);
    }
    if (start >= 0) { out.push_back({start, n - start}); }
    return out;
}

bool matches(UnitsView b, int k, std::u16string_view s)
{
    return k + static_cast<int>(s.size()) <= static_cast<int>(b.size()) && b.substr(static_cast<std::size_t>(k), s.size()) == s;
}

// `ReaderLinkScan`: the block without its link syntax and anchors; `from[k]` is the source unit of `text[k]`.
struct Scan {
    Units text;
    std::vector<int> from;
    std::vector<int> linkOf;                        // per unit of `text`: its index in `targets`, or -1
    std::vector<std::string> targets;
    std::map<int, std::vector<std::string>> anchors;   // anchor names, by the index in `text` they precede

    Scan(UnitsView b, int base)
    {
        const int n = static_cast<int>(b.size());
        int i = 0;
        while (i < n) {
            const char16_t c = b[static_cast<std::size_t>(i)];
            if (c == u'\\' && i + 1 < n) { add(b, base, i); add(b, base, i + 1); i += 2; continue; }   // an escape stays
            if (c == u'<') {
                std::string name;
                if (const int end = anchor(b, i, name); end > 0) { anchors[static_cast<int>(text.size())].push_back(name); i = end; continue; }
            }
            if (c == u'[' && (i == 0 || b[static_cast<std::size_t>(i - 1)] != u'!')) {
                if (const int end = link(b, base, i); end > 0) { i = end; continue; }
            }
            add(b, base, i);
            ++i;
        }
    }

    void add(UnitsView b, int base, int k) { text.push_back(b[static_cast<std::size_t>(k)]); from.push_back(base + k); linkOf.push_back(-1); }

    static int anchor(UnitsView b, int i, std::string& name)   // `<a id="…"></a>`, `<a name="…"/>`: the index after it, or 0
    {
        if (!matches(b, i, u"<a ")) { return 0; }
        int k = i + 3;
        if (matches(b, k, u"id=\"")) { k += 4; }
        else if (matches(b, k, u"name=\"")) { k += 6; }
        else { return 0; }
        const auto close = b.find(u'"', static_cast<std::size_t>(k));
        if (close == UnitsView::npos) { return 0; }
        name = toUtf8(Units(b.substr(static_cast<std::size_t>(k), close - static_cast<std::size_t>(k))));
        k = static_cast<int>(close) + 1;
        if (matches(b, k, u"></a>")) { return k + 5; }
        if (matches(b, k, u"/>")) { return k + 2; }
        return 0;
    }

    int link(UnitsView b, int base, int i)   // `[words](target)`: the words appended; the index after it, or 0
    {
        const int n = static_cast<int>(b.size());
        Units words;
        std::vector<int> wordsFrom;
        int k = i + 1;
        while (k < n && b[static_cast<std::size_t>(k)] != u']' && b[static_cast<std::size_t>(k)] != u'\n') {
            if (b[static_cast<std::size_t>(k)] == u'\\' && k + 1 < n && b[static_cast<std::size_t>(k + 1)] == u']') {
                words.push_back(u']'); wordsFrom.push_back(base + k + 1); k += 2; continue;
            }
            words.push_back(b[static_cast<std::size_t>(k)]); wordsFrom.push_back(base + k);
            ++k;
        }
        if (!(k + 1 < n && b[static_cast<std::size_t>(k)] == u']' && b[static_cast<std::size_t>(k + 1)] == u'(' && !words.empty())) { return 0; }
        int close = k + 2;
        while (close < n && b[static_cast<std::size_t>(close)] != u')' && b[static_cast<std::size_t>(close)] != u'\n'
               && b[static_cast<std::size_t>(close)] != u' ') { ++close; }
        if (close >= n || b[static_cast<std::size_t>(close)] != u')' || close <= k + 2) { return 0; }
        targets.push_back(toUtf8(Units(b.substr(static_cast<std::size_t>(k + 2), static_cast<std::size_t>(close - k - 2)))));
        text += words;
        from.insert(from.end(), wordsFrom.begin(), wordsFrom.end());
        linkOf.insert(linkOf.end(), words.size(), static_cast<int>(targets.size()) - 1);
        return close + 1;
    }
};

} // namespace

ReaderText readerText(UnitsView u)
{
    ReaderText out;
    const auto put = [&](char16_t c, int source) {
        const int at = static_cast<int>(out.text.size());
        out.text.push_back(c);
        if (source < 0) { return; }
        auto& s = out.segments;
        if (!s.empty() && s.back().drawn + s.back().length == at && s.back().source + s.back().length == source) {
            ++s.back().length;
        } else {
            s.push_back({at, source, 1});
        }
    };
    std::vector<std::pair<int, std::string>> linkAt;   // per drawn unit kept from a link: (drawn, target)
    std::vector<std::pair<int, std::vector<std::string>>> anchors;   // (source unit, names), in order
    std::vector<std::pair<int, int>> headings;   // a heading line's first and last unit drawn
    bool previousBody = false;
    const auto all = blocks(u);
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Range r = all[i];
        int end = r.location + r.length;
        if (end > r.location && u[static_cast<std::size_t>(end - 1)] == u'\n') { --end; }   // the gap is added below
        const Scan scan(u.substr(static_cast<std::size_t>(r.location), static_cast<std::size_t>(end - r.location)), r.location);
        const UnitsView b = scan.text;
        const Analysis16 a = analyzeUnits(b);
        std::set<int> hidden;
        for (const auto& m : a.markers) { for (int k = m.range.location; k < m.range.end(); ++k) { hidden.insert(k); } }
        for (const auto& h : a.headings) { for (int k = h.prefix.location; k < h.prefix.end(); ++k) { hidden.insert(k); } }
        if (i > 0) { put(u'\n', -1); put(u'\n', -1); }   // one blank line between blocks
        const int n = static_cast<int>(b.size());
        for (const auto& [k, names] : scan.anchors) { anchors.emplace_back(k < n ? scan.from[static_cast<std::size_t>(k)] : end, names); }
        int lineStart = 0;
        while (lineStart < n) {
            int lineEnd = lineStart;
            while (lineEnd < n && b[static_cast<std::size_t>(lineEnd)] != u'\n') { ++lineEnd; }
            const auto h = std::find_if(a.headings.begin(), a.headings.end(), [&](const auto& x) { return x.line.location == lineStart; });
            const bool heading = h != a.headings.end();
            const int first = static_cast<int>(out.text.size());
            for (int k = lineStart; k < lineEnd; ++k) {
                if (hidden.contains(k)) { continue; }
                if (const int st = a.style(k); st != 0) {
                    const int d = static_cast<int>(out.text.size());
                    auto& r = out.styles;
                    if (!r.empty() && r.back().drawn + r.back().length == d && r.back().style == st) { ++r.back().length; }
                    else { r.push_back({d, 1, st}); }
                }
                if (const int l = scan.linkOf[static_cast<std::size_t>(k)]; l >= 0) {
                    linkAt.emplace_back(static_cast<int>(out.text.size()), scan.targets[static_cast<std::size_t>(l)]);
                }
                put(b[static_cast<std::size_t>(k)], scan.from[static_cast<std::size_t>(k)]);
            }
            if (heading && static_cast<int>(out.text.size()) > first) { headings.emplace_back(first, static_cast<int>(out.text.size()) - 1); }
            out.lines.push_back({first, static_cast<int>(out.text.size()) - first, heading ? h->level : 0, lineStart == 0, previousBody});
            if (lineEnd < n) { put(u'\n', scan.from[static_cast<std::size_t>(lineEnd)]); }
            lineStart = lineEnd + 1;
        }
        previousBody = a.headings.empty();
    }
    // Links: runs of drawn units of one link (a hidden marker inside the words does not split it).
    for (const auto& [d, target] : linkAt) {
        if (!out.links.empty() && out.links.back().drawn + out.links.back().length == d && out.links.back().target == target) {
            ++out.links.back().length;
        } else {
            out.links.push_back({d, 1, target});
        }
    }
    // Targets: each anchor on the next non-newline unit drawn at or after it; then each heading's slug on its first unit.
    std::map<int, std::vector<std::string>> on;
    std::size_t next = 0;
    for (const auto& g : out.segments) {
        for (int j = 0; j < g.length && next < anchors.size(); ++j) {
            const int d = g.drawn + j;
            if (out.text[static_cast<std::size_t>(d)] == u'\n') { continue; }
            while (next < anchors.size() && anchors[next].first <= g.source + j) {
                auto& names = on[d];
                names.insert(names.end(), anchors[next].second.begin(), anchors[next].second.end());
                ++next;
            }
        }
    }
    for (const auto& [first, last] : headings) {
        on[first].push_back(scrivi::manuscript::headingSlug(toUtf8(out.text.substr(static_cast<std::size_t>(first),
                                                                                    static_cast<std::size_t>(last - first + 1)))));
    }
    for (auto& [d, names] : on) { out.targets.push_back({d, std::move(names)}); }
    return out;
}

} // namespace scrivi::markdown
