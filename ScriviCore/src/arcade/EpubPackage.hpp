#pragma once
// An EPUB as a zip: its parts, its package document (OPF) and paths inside it — shared by what the Arcade reads of a book
// (`ArcadeDocuments.cpp`) and by its import as a manuscript (`ManuscriptEpub.cpp`, T-0784).

#include "miniz.h"
#include "pugixml.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace scrivi::epub {

inline constexpr std::size_t kMaxPart = 32u << 20;   // a package document or cover far past any real one is not inflated

struct Zip {
    mz_zip_archive z{};
    bool open = false;
    explicit Zip(std::string_view bytes) { open = mz_zip_reader_init_mem(&z, bytes.data(), bytes.size(), 0); }
    ~Zip() { if (open) mz_zip_reader_end(&z); }
    Zip(const Zip&) = delete;
    Zip& operator=(const Zip&) = delete;

    [[nodiscard]] bool has(const std::string& name) { return open && mz_zip_reader_locate_file(&z, name.c_str(), nullptr, 0) >= 0; }
    std::optional<std::string> read(const std::string& name) {
        if (!open) return std::nullopt;
        const int index = mz_zip_reader_locate_file(&z, name.c_str(), nullptr, 0);
        if (index < 0) return std::nullopt;
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z, static_cast<mz_uint>(index), &st) || st.m_uncomp_size > kMaxPart) return std::nullopt;
        std::size_t size = 0;
        void* data = mz_zip_reader_extract_to_heap(&z, static_cast<mz_uint>(index), &size, 0);
        if (data == nullptr) return std::nullopt;
        std::string out(static_cast<const char*>(data), size);
        mz_free(data);
        return out;
    }
};

// An element's or attribute's name without its namespace prefix.
inline std::string_view local(const char* name) {
    std::string_view n{name};
    const auto colon = n.find(':');
    return colon == std::string_view::npos ? n : n.substr(colon + 1);
}

// Every element named `name` (any namespace) below `root`, in document order (pugixml's XPath is compiled out).
inline std::vector<pugi::xml_node> descendants(const pugi::xml_node& root, std::string_view name) {
    std::vector<pugi::xml_node> out;
    for (auto n = root.first_child(); n; ) {
        if (n.type() == pugi::node_element && local(n.name()) == name) out.push_back(n);
        if (n.first_child()) { n = n.first_child(); continue; }
        while (n && !n.next_sibling() && n != root) n = n.parent();
        if (!n || n == root) break;
        n = n.next_sibling();
    }
    return out;
}

inline bool parse(pugi::xml_document& doc, const std::string& xml) {
    return static_cast<bool>(doc.load_buffer(xml.data(), xml.size(), pugi::parse_default));   // no DTD is read
}

inline std::string attr(const pugi::xml_node& node, std::string_view name) {
    for (auto a : node.attributes()) if (local(a.name()) == name) return a.value();
    return {};
}

inline std::string trimmed(std::string_view s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string_view::npos) return {};
    return std::string(s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1));
}

inline std::string lower(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// A path in the package: `href` relative to the OPF's folder, percent-escapes undone, `..` resolved.
inline std::string packagePath(const std::string& opfPath, const std::string& href) {
    std::string decoded;
    for (std::size_t i = 0; i < href.size(); ++i) {
        if (href[i] == '%' && i + 2 < href.size() && std::isxdigit(static_cast<unsigned char>(href[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(href[i + 2]))) {
            decoded += static_cast<char>(std::stoi(href.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else if (href[i] == '#') {
            break;
        } else {
            decoded += href[i];
        }
    }
    const auto slash = opfPath.rfind('/');
    std::string joined = (slash == std::string::npos ? std::string{} : opfPath.substr(0, slash + 1)) + decoded;
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= joined.size()) {
        const auto end = std::min(joined.find('/', start), joined.size());
        const std::string part = joined.substr(start, end - start);
        if (part == "..") { if (!parts.empty()) parts.pop_back(); }
        else if (!part.empty() && part != ".") parts.push_back(part);
        start = end + 1;
    }
    std::string out;
    for (const auto& p : parts) out += (out.empty() ? "" : "/") + p;
    return out;
}

// The package document: its path in the zip, parsed. False when there is none.
inline bool openPackage(Zip& zip, std::string& opfPath, pugi::xml_document& opf) {
    const auto containerXml = zip.read("META-INF/container.xml");
    pugi::xml_document container;
    if (!containerXml || !parse(container, *containerXml)) return false;
    for (const auto& n : descendants(container, "rootfile")) {
        opfPath = attr(n, "full-path");
        if (!opfPath.empty()) break;
    }
    const auto opfXml = opfPath.empty() ? std::nullopt : zip.read(opfPath);
    return opfXml && parse(opf, *opfXml);
}

}  // namespace scrivi::epub
