// runtime/artifact/include/saguaro/artifact/gguf_source.hpp - GgufSource: artifact::Source over a plain
// GGUF, single or split (PLAN-migration P8 item 3; ref/ARCH-saguaro.md section 11's GgufSource).
//
// It WRAPS the reader the QFN engine already uses for GGUF - strata::GgufModel / strata::GgufFile in
// engines/qfn/include/strata/artifact/gguf_reader.hpp (mmap, multi-shard via gguf_split_paths, the split-key
// validation) - and adds no parsing of its own: the tensor list, the offsets and the bytes are the wrapped
// reader's.  The wrap sits behind a pimpl so this header, and every consumer that includes it, needs nothing
// from engines/qfn on its include path; the engine's headers are seen only by gguf_source.cpp.
#pragma once

#include "saguaro/artifact/source.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace saguaro::artifact {

class GgufSource : public Source {
public:
    ~GgufSource() override;

    /// Open the GGUF model `any_shard` belongs to: a split model's ANY shard opens it with all of its
    /// siblings (strata::gguf_split_paths' contract - the metadata shard first, a missing shard an error),
    /// a plain file opens as the one-shard model it is.  Null and `err` on any failure the wrapped reader
    /// reports (a bad magic, a version it does not read, a split whose keys disagree), its message converted
    /// - no exception crosses this boundary (ARCH section 12).
    static std::unique_ptr<GgufSource> create(const std::filesystem::path& any_shard, std::string& err);

    const char* kind() const override { return "gguf"; }
    std::vector<TensorRef> tensors() const override;
    const TensorRef* find(std::string_view name) const override;
    bool read(const TensorRef& t, uint64_t at, void* buf, size_t n) override;
    bool read(std::string_view name, uint64_t at, void* buf, size_t n) override;
    bool map(const TensorRef& t, MappedView& out) override;
    bool identity(uint64_t& out, std::string& err) const override;
    const std::string& error() const override { return err_; }

private:
    GgufSource() = default;
    struct Impl;
    std::unique_ptr<Impl> impl_;
    mutable std::string err_;
};

}  // namespace saguaro::artifact