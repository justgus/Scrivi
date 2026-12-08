#include "arcade/CollectionPackage.hpp"

#include "project_package/ProjectArchive.hpp"

#include "miniz.h"

#include <random>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace scrivi::arcade {

namespace {

Error ioError(std::string message, std::string path) {
    return {.code = ErrorCode::ioError, .message = std::move(message), .path = std::move(path)};
}
Error refused(std::string message, std::string path, std::string detail) {
    return {.code = ErrorCode::invalidArgument, .message = std::move(message), .path = std::move(path), .detail = std::move(detail)};
}

std::string zipError(mz_zip_archive& z) { return mz_zip_get_error_string(mz_zip_get_last_error(&z)); }

std::string uniqueSuffix() {
    std::random_device rd;
    std::ostringstream s;
    s << std::hex << rd() << rd();
    return s.str();
}

bool addFile(mz_zip_archive& z, const std::string& name, const fs::path& file, bool store) {
    return mz_zip_writer_add_file(&z, name.c_str(), file.string().c_str(), nullptr, 0,
                                  store ? MZ_NO_COMPRESSION : MZ_DEFAULT_LEVEL) != 0;
}

// A folder whole, as `name/<relative>`; symlinks are not followed.
Result<void> addFolder(mz_zip_archive& z, const std::string& name, const fs::path& root, bool store) {
    if (!mz_zip_writer_add_mem(&z, (name + "/").c_str(), "", 0, 0)) {   // "" not nullptr: see ProjectArchive's addTree
        return Result<void>::failure(ioError("could not write to the package: " + zipError(z), root.string()));
    }
    std::error_code ec;
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        const auto status = it->symlink_status(ec);
        if (ec || fs::is_symlink(status)) continue;
        const auto entry = name + "/" + it->path().lexically_relative(root).generic_string();
        const bool added = fs::is_directory(status) ? mz_zip_writer_add_mem(&z, (entry + "/").c_str(), "", 0, 0) != 0
                         : fs::is_regular_file(status) ? addFile(z, entry, it->path(), store)
                                                       : true;
        if (!added) return Result<void>::failure(ioError("could not add a file to the package: " + zipError(z), it->path().string()));
    }
    if (ec) return Result<void>::failure(ioError("could not read " + ec.message(), root.string()));
    return Result<void>::success();
}

}  // namespace

Result<void> writePackage(const std::string& destPath, const std::vector<PackageEntry>& entries) {
    const auto partial = destPath + "." + uniqueSuffix() + ".tmp";
    mz_zip_archive z{};
    if (!mz_zip_writer_init_file_v2(&z, partial.c_str(), 0, MZ_ZIP_FLAG_WRITE_ZIP64)) {
        return Result<void>::failure(ioError("could not create the package: " + zipError(z), destPath));
    }
    auto fail = [&](Error e) {
        mz_zip_writer_end(&z);
        std::error_code ec;
        fs::remove(partial, ec);
        return Result<void>::failure(std::move(e));
    };
    for (const auto& e : entries) {
        std::error_code ec;
        if (e.file.empty()) {
            if (!mz_zip_writer_add_mem(&z, e.name.c_str(), e.bytes.data(), e.bytes.size(), e.store ? MZ_NO_COMPRESSION : MZ_DEFAULT_LEVEL))
                return fail(ioError("could not write to the package: " + zipError(z), destPath));
        } else if (fs::is_directory(e.file, ec)) {
            if (auto r = addFolder(z, e.name, e.file, e.store); !r.ok()) return fail(r.error());
        } else if (!addFile(z, e.name, e.file, e.store)) {
            return fail(ioError("could not add a file to the package: " + zipError(z), e.file.string()));
        }
    }
    if (!mz_zip_writer_finalize_archive(&z)) return fail(ioError("could not finish the package: " + zipError(z), destPath));
    mz_zip_writer_end(&z);
    std::error_code ec;
    fs::rename(partial, destPath, ec);
    if (ec) {
        fs::remove(partial, ec);
        return Result<void>::failure(ioError("could not move the package into place", destPath));
    }
    return Result<void>::success();
}

struct Package::Impl {
    mz_zip_archive z{};
    bool open = false;
    std::string path;
    std::vector<std::string> names;   // by index
    util::JsonDoc manifest;
    ~Impl() { if (open) mz_zip_reader_end(&z); }
};

Package::Package(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
Package::Package(Package&&) noexcept = default;
Package& Package::operator=(Package&&) noexcept = default;
Package::~Package() = default;

Result<Package> Package::open(const std::string& path) {
    using R = Result<Package>;
    auto impl = std::make_unique<Impl>();
    impl->path = path;
    if (!mz_zip_reader_init_file(&impl->z, path.c_str(), 0)) return R::failure(refused("not an Inkwyn Collection", path, "notACollection"));
    impl->open = true;
    for (mz_uint i = 0, n = mz_zip_reader_get_num_files(&impl->z); i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&impl->z, i, &st)) return R::failure(refused("the Collection file is damaged", path, "notACollection"));
        impl->names.emplace_back(st.m_filename);
    }
    Package p{std::move(impl)};
    auto text = p.read(kPackageManifest);
    auto manifest = text.ok() ? util::parseJson(text.value()) : Result<util::JsonDoc>::failure(text.error());
    if (!manifest.ok() || !manifest.value().isObject()) return R::failure(refused("not an Inkwyn Collection", path, "notACollection"));
    const auto schema = manifest.value().getString("schema");
    if (schema != kPackageSchema) {
        const bool later = schema.starts_with("scrivi.collection-package.v");
        return R::failure(later ? refused("this Collection was made by a later version of Inkwyn", path, "laterSchema")
                                : refused("not an Inkwyn Collection", path, "notACollection"));
    }
    // A package, then: every entry must stay inside it, under its three tops.
    for (const auto& name : p.impl_->names) {
        const auto top = name.substr(0, name.find('/'));
        if (!project_package::ProjectArchive::safeEntryName(name) ||
            (name != kPackageManifest && !((top == "collected" || top == "history") && name.size() > top.size() + 1))) {
            return R::failure(refused("the Collection file holds a path it should not: " + name, path, "unsafeEntry"));
        }
    }
    p.impl_->manifest = std::move(manifest.value());
    return R::success(std::move(p));
}

const util::JsonDoc& Package::manifest() const { return impl_->manifest; }

bool Package::has(std::string_view name) const {
    const std::string folder = std::string(name) + "/";
    for (const auto& n : impl_->names) {
        if (n == name || n.starts_with(folder)) return true;
    }
    return false;
}

Result<std::string> Package::read(std::string_view name) const {
    std::size_t size = 0;
    void* data = mz_zip_reader_extract_file_to_heap(&impl_->z, std::string(name).c_str(), &size, 0);
    if (data == nullptr) return Result<std::string>::failure(refused("the Collection file has no " + std::string(name), impl_->path, "notACollection"));
    std::string out(static_cast<const char*>(data), size);
    mz_free(data);
    return Result<std::string>::success(std::move(out));
}

Result<void> Package::extract(std::string_view name, const fs::path& to) const {
    const std::string folder = std::string(name) + "/";
    std::error_code ec;
    for (mz_uint i = 0; i < impl_->names.size(); ++i) {
        const auto& n = impl_->names[i];
        fs::path out;
        if (n == name) out = to;
        else if (n.starts_with(folder)) out = to / fs::path(n.substr(folder.size()));
        else continue;
        if (mz_zip_reader_is_file_a_directory(&impl_->z, i)) {
            fs::create_directories(out, ec);
        } else {
            fs::create_directories(out.parent_path(), ec);
            if (!ec && !mz_zip_reader_extract_to_file(&impl_->z, i, out.string().c_str(), 0))
                return Result<void>::failure(ioError("could not unpack " + n + ": " + zipError(impl_->z), impl_->path));
        }
        if (ec) return Result<void>::failure(ioError("could not unpack " + n + ": " + ec.message(), out.string()));
    }
    return Result<void>::success();
}

}  // namespace scrivi::arcade
