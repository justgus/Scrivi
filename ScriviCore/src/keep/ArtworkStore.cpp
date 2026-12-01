#include "keep/ArtworkStore.hpp"

#include "util/PathUtils.hpp"

namespace scrivi::keep {
namespace {

using R = Result<util::JsonDoc>;

R refuse(ErrorCode code, std::string message) { return R::failure({.code = code, .message = std::move(message)}); }

util::JsonDoc copyOf(const util::JsonDoc& d) { return std::move(util::parseJson(d.dump(0)).value()); }

std::string historyPath(const std::string& root) { return util::join(util::join(root, "artwork"), "history.json"); }

// The history, or an empty one when the work has none yet.
R readHistory(FileSystem& fs, const std::string& root) {
    const auto path = historyPath(root);
    auto there = fs.exists(path);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) {
        util::JsonDoc empty;
        empty.setString("schema", kArtworkSchema);
        empty.setString("current", "");
        return R::success(std::move(empty));
    }
    auto text = fs.readTextFile(path);
    if (!text.ok()) return R::failure(text.error());
    auto parsed = util::parseJson(text.value());
    if (!parsed.ok()) return R::failure(util::inFile(parsed.error(), path));
    if (!parsed.value().isObject()) return refuse(ErrorCode::invalidArgument, "artwork/history.json is not a JSON object");
    return parsed;
}

// The current entry into project.json, so the summary draws the Folio without reading the history.
Result<void> pointProjectAt(FileSystem& fs, const std::string& root, const util::JsonDoc& entry) {
    const auto path = util::join(root, "project.json");
    auto text = fs.readTextFile(path);
    if (!text.ok()) return Result<void>::failure(text.error());
    auto parsed = util::parseJson(text.value());
    if (!parsed.ok()) return Result<void>::failure(util::inFile(parsed.error(), path));
    if (!parsed.value().isObject()) {
        return Result<void>::failure({.code = ErrorCode::invalidArgument, .message = "project.json is not a JSON object"});
    }
    auto doc = std::move(parsed.value());
    const auto colour = entry.getSubDoc("design").getSubDoc("colour");
    util::JsonDoc a;
    a.setString("entryID", entry.getString("entryID"));
    a.setString("image", entry.getString("image"));
    a.setString("mode", entry.getString("mode"));
    a.setString("field", colour.getString("field"));
    a.setString("ink", colour.getString("ink"));
    if (entry.getSubDoc("design").contains("focus")) a.setSubDoc("focus", entry.getSubDoc("design").getSubDoc("focus"));   // a cover's (SP-251)
    doc.setSubDoc("artwork", std::move(a));
    return fs.atomicWriteTextFile(path, doc.dump(2));
}

// Appends `entry` (whose image is already in place), makes it current, and points project.json at it.
R record(CoreServices& services, const std::string& root, util::JsonDoc history, util::JsonDoc entry) {
    auto& fs = *services.fileSystem;
    const std::string id = entry.getString("entryID");
    history.setString("current", id);
    history.appendToArray("entries", copyOf(entry));
    if (auto w = fs.atomicWriteTextFile(historyPath(root), history.dump(2)); !w.ok()) {
        (void)fs.removeFile(util::join(root, entry.getString("image")));   // no image without its entry
        return R::failure(w.error());
    }
    if (auto p = pointProjectAt(fs, root, entry); !p.ok()) return R::failure(p.error());
    util::JsonDoc out;
    out.setString("current", id);
    out.setSubDoc("entry", std::move(entry));
    return R::success(std::move(out));
}

// An entry's ID: the provider's UUID (v7, time-ordered) under its own prefix — the object provider's kind prefix means nothing here.
std::string newEntryID(CoreServices& services) {
    const std::string id = services.uuidProvider->newObjectID().value;
    const auto us = id.find('_');
    return "art_" + (us == std::string::npos ? id : id.substr(us + 1));
}

Result<void> copyInto(FileSystem& fs, const std::string& from, const std::string& to) {
    return fs.copyFileInBlocks(from, to, 1 << 16, [] { return Result<void>::success(); });
}

}  // namespace

R artworkHistory(FileSystem& fs, const std::string& root) {
    auto h = readHistory(fs, root);
    if (!h.ok()) return h;
    util::JsonDoc out;
    out.setString("current", h.value().getString("current"));
    for (std::size_t i = 0; i < h.value().arraySize("entries"); ++i) out.appendToArray("entries", h.value().arrayItem("entries", i));
    return R::success(std::move(out));
}

R commitArtwork(CoreServices& services, const std::string& root, const std::string& mode, const util::JsonDoc& design,
                const std::string& imagePath) {
    if (mode != "glyph" && mode != "design" && mode != "cover") return refuse(ErrorCode::invalidArgument, "unknown artwork mode: " + mode);
    if (!design.isObject()) return refuse(ErrorCode::invalidArgument, "design must be a JSON object");
    auto& fs = *services.fileSystem;
    auto isFile = fs.exists(imagePath);
    if (!isFile.ok() || !isFile.value()) return refuse(ErrorCode::invalidArgument, "the image to commit does not exist: " + imagePath);
    auto history = readHistory(fs, root);
    if (!history.ok()) return history;

    const std::string id = newEntryID(services);
    const std::string image = "artwork/" + id + ".png";
    if (auto d = fs.createDirectories(util::join(root, "artwork")); !d.ok()) return R::failure(d.error());
    if (auto c = copyInto(fs, imagePath, util::join(root, image)); !c.ok()) return R::failure(c.error());

    util::JsonDoc entry;
    entry.setString("entryID", id);
    entry.setString("committedAt", services.clock->nowUTC());
    entry.setString("mode", mode);
    entry.setString("image", image);
    entry.setSubDoc("design", copyOf(design));
    return record(services, root, std::move(history.value()), std::move(entry));
}

R restoreArtwork(CoreServices& services, const std::string& root, const std::string& entryID) {
    auto& fs = *services.fileSystem;
    auto history = readHistory(fs, root);
    if (!history.ok()) return history;
    const auto& h = history.value();
    for (std::size_t i = 0; i < h.arraySize("entries"); ++i) {
        const auto old = h.arrayItem("entries", i);
        if (old.getString("entryID") != entryID) continue;
        const std::string id = newEntryID(services);
        const std::string image = "artwork/" + id + ".png";
        if (auto c = copyInto(fs, util::join(root, old.getString("image")), util::join(root, image)); !c.ok()) return R::failure(c.error());
        util::JsonDoc entry;
        entry.setString("entryID", id);
        entry.setString("committedAt", services.clock->nowUTC());
        entry.setString("mode", old.getString("mode"));
        entry.setString("image", image);
        entry.setString("restoredFrom", entryID);
        entry.setSubDoc("design", old.getSubDoc("design"));
        return record(services, root, std::move(history.value()), std::move(entry));
    }
    return refuse(ErrorCode::invalidArgument, "no artwork entry " + entryID);
}

}  // namespace scrivi::keep
