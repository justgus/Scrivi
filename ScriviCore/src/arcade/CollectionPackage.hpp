#pragma once
// EP-064 S4 (SP-270, T-0813/T-0814): the `.inkwyncollection` file — rulings Q3 and Q4.
//
// A zip (ZIP64, miniz, as the project archive is) whose first entry is `collection.json` (scrivi.collection-package.v1); then
// `collected/<id>.json`, `collected/<id>/cover.*`, and as chosen `collected/<id>/original.*` + `text.md` and `history/<id>.jsonl`.
// Only the zip is here: what goes in, and what an import makes of it, is the Arcade endpoints' (scrivi_c_api.cpp).

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace scrivi::arcade {

inline constexpr std::string_view kPackageManifest = "collection.json";
inline constexpr std::string_view kPackageSchema = "scrivi.collection-package.v1";

struct PackageEntry {
    std::string name;             // its name in the zip
    std::string bytes;            // the contents, when `file` is empty
    std::filesystem::path file;   // a file, or a folder (a `.scriv`) added whole under `name/`
    bool store = false;           // stored, not compressed (Q3: documents already are)
};

// Writes `entries` in order to `destPath` through a partial file renamed into place: a failure leaves nothing there.
[[nodiscard]] Result<void> writePackage(const std::string& destPath, const std::vector<PackageEntry>& entries);

// A package opened for import. open() refuses (invalidArgument, detail): "notACollection" (not a zip, no manifest, damaged),
// "laterSchema" (a later version's), "unsafeEntry" (a name that would leave the folder, or outside the three tops).
class Package {
public:
    [[nodiscard]] static Result<Package> open(const std::string& path);
    Package(Package&&) noexcept;
    Package& operator=(Package&&) noexcept;
    ~Package();

    [[nodiscard]] const util::JsonDoc& manifest() const;
    // A file entry, or (a folder) any entry under `name/`.
    [[nodiscard]] bool has(std::string_view name) const;
    [[nodiscard]] Result<std::string> read(std::string_view name) const;
    // A file to `to`, or every entry under `name/` into the folder `to`.
    [[nodiscard]] Result<void> extract(std::string_view name, const std::filesystem::path& to) const;

private:
    struct Impl;
    explicit Package(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace scrivi::arcade
