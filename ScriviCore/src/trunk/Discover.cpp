// [SP-297] T-0912: see Discover.hpp.
#include "trunk/Discover.hpp"

#include "keep/Seed.hpp"
#include "trunk/Unicode.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace scrivi::trunk {
namespace {

struct Item {
    std::string id;
    std::set<std::string> objects;
    std::map<std::string, double> words;   // word → count
};

using Vec = std::map<std::string, double>;

double cosine(const Vec& a, const Vec& b) {
    double dot = 0, na = 0, nb = 0;
    for (const auto& [k, v] : a) {
        na += v * v;
        if (auto it = b.find(k); it != b.end()) dot += v * it->second;
    }
    for (const auto& [k, v] : b) nb += v * v;
    return na > 0 && nb > 0 ? dot / std::sqrt(na * nb) : 0;
}

// Each item's terms weighted by rarity across the items (idf, smoothed so a term everything has still counts a little).
std::vector<Vec> weighted(const std::vector<Item>& items, bool words) {
    std::unordered_map<std::string, double> df;
    for (const auto& it : items) {
        if (words) for (const auto& [w, c] : it.words) df[w] += 1;
        else for (const auto& o : it.objects) df[o] += 1;
    }
    const double n = static_cast<double>(items.size());
    std::vector<Vec> out(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (words) for (const auto& [w, c] : items[i].words) out[i][w] = (1 + std::log(c)) * std::log(1 + n / df[w]);
        else for (const auto& o : items[i].objects) out[i][o] = std::log(1 + n / df[o]);
    }
    return out;
}

// Pairwise similarity, scaled to [0, 1] across the pairs (all equal → all 0: it tells nothing apart).
std::vector<std::vector<double>> scaled(const std::vector<Vec>& v) {
    const std::size_t n = v.size();
    std::vector<std::vector<double>> s(n, std::vector<double>(n, 0));
    double lo = 1e300, hi = -1e300;
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j) {
            s[i][j] = s[j][i] = cosine(v[i], v[j]);
            lo = std::min(lo, s[i][j]);
            hi = std::max(hi, s[i][j]);
        }
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) s[i][j] = hi > lo ? (s[i][j] - lo) / (hi - lo) : 0;
    return s;
}

double unit(std::uint64_t h) { return static_cast<double>(h >> 11) * (1.0 / 9007199254740992.0); }

}  // namespace

Result<util::JsonDoc> discover(const util::JsonDoc& input) {
    using R = Result<util::JsonDoc>;
    if (!input.isObject()) return R::failure({.code = ErrorCode::invalidArgument, .message = "input must be a JSON object"});
    const std::string seed = input.getString("seed");
    if (seed.empty()) return R::failure({.code = ErrorCode::invalidArgument, .message = "seed is required"});

    std::vector<Item> items;
    for (std::size_t i = 0; i < input.arraySize("objects"); ++i) {
        const auto o = input.arrayItem("objects", i);
        Item it{.id = o.getString("id")};
        if (it.id.empty()) return R::failure({.code = ErrorCode::invalidArgument, .message = "every object needs an id"});
        for (auto& x : o.getStringArray("objects")) it.objects.insert(std::move(x));
        if (o.contains("words")) {
            const auto w = o.getSubDoc("words");
            for (const auto& k : w.objectKeys()) if (const double c = w.getDouble(k); c > 0) it.words[k] = c;
        }
        if (const std::string text = o.getString("text"); !text.empty()) {
            for (const auto& span : words(text)) it.words[wordKey(std::string_view(text).substr(span.begin, span.end - span.begin), false)] += 1;
        }
        items.push_back(std::move(it));
    }

    // Q6: only what is tied to every criterion.
    if (const auto criteria = input.getStringArray("criteria"); !criteria.empty()) {
        std::erase_if(items, [&](const Item& it) {
            return !std::ranges::all_of(criteria, [&](const std::string& c) { return it.objects.contains(c); });
        });
    }

    util::JsonDoc out;
    out.copyMember("order", util::parseJson(R"({"a":[]})").value(), "a");
    const std::size_t n = items.size();

    // Q7: the chosen object, then what shares a World object with it, most related first.
    if (const std::string related = input.getString("related"); !related.empty()) {
        const auto at = std::ranges::find(items, related, &Item::id);
        if (at == items.end()) return R::failure({.code = ErrorCode::invalidArgument, .message = "related is not among the objects"});
        const std::size_t r = static_cast<std::size_t>(at - items.begin());
        const auto rel = weighted(items, false);
        std::vector<std::pair<double, std::size_t>> near;
        for (std::size_t i = 0; i < n; ++i) {
            if (i == r) continue;
            const bool shares = std::ranges::any_of(items[i].objects, [&](const std::string& o) { return items[r].objects.contains(o); });
            if (shares) near.emplace_back(cosine(rel[r], rel[i]), i);
        }
        std::ranges::sort(near, [&](const auto& a, const auto& b) {
            return a.first != b.first ? a.first > b.first : items[a.second].id < items[b.second].id;
        });
        out.appendStringToArray("order", items[r].id);
        for (const auto& [s, i] : near) out.appendStringToArray("order", items[i].id);
        return R::success(std::move(out));
    }

    double wr = 50, wl = 30, wc = 20;
    if (input.contains("weights")) {
        const auto w = input.getSubDoc("weights");
        wr = std::max(0.0, w.getDouble("relational", wr));
        wl = std::max(0.0, w.getDouble("lexical", wl));
        wc = std::max(0.0, w.getDouble("chance", wc));
    }
    if (wr + wl + wc <= 0 || n < 2) {   // Q9: nothing to weigh by — the order given
        for (const auto& it : items) out.appendStringToArray("order", it.id);
        return R::success(std::move(out));
    }

    const auto rel = scaled(weighted(items, false));
    const auto lex = scaled(weighted(items, true));
    auto chance = [&](std::size_t i, std::size_t j) {
        const std::string a = std::min(items[i].id, items[j].id), b = std::max(items[i].id, items[j].id);
        return unit(keep::seedFor("trunk.discover.pair", seed + "|" + a + "|" + b));
    };
    std::vector<std::vector<double>> aff(n, std::vector<double>(n, 0));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j)
            aff[i][j] = aff[j][i] = (wr * rel[i][j] + wl * lex[i][j] + wc * chance(i, j)) / (wr + wl + wc);

    // Q3, Q4a: the seed picks where the chain starts; each step goes to the most related object left (ties by ID).
    std::size_t cur = 0;
    std::uint64_t best = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const auto h = keep::seedFor("trunk.discover.start", seed + "|" + items[i].id);
        if (i == 0 || h > best) { best = h; cur = i; }
    }
    std::vector<bool> used(n, false);
    for (std::size_t step = 0; step < n; ++step) {
        used[cur] = true;
        out.appendStringToArray("order", items[cur].id);
        std::size_t next = n;
        for (std::size_t j = 0; j < n; ++j) {
            if (used[j]) continue;
            if (next == n || aff[cur][j] > aff[cur][next] || (aff[cur][j] == aff[cur][next] && items[j].id < items[next].id)) next = j;
        }
        if (next == n) break;
        cur = next;
    }
    return R::success(std::move(out));
}

}  // namespace scrivi::trunk
