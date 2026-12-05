// fnxf_xiii_2 (2026-12-05): the boot menu's "Check game files" (Debug settings): every file named in the assets folder's
// fnxf_xiii_2_hashes.txt read and its MD5 compared with the list's. The list has md5sum's lines,
// "<32 hex digits>  <path under the assets folder>" ('*' before the path and '\' in it are taken too; empty lines and
// lines starting with '#' are skipped); tools/make_asset_hashes.py writes it from a folder known to be right.
// The work is done in steps (Step) so the menu keeps drawing its progress and B can stop it.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "renut_engine/gpu/nx_shaders/nx_file.h"

namespace renut::nxs {

class Md5 {
 public:
  Md5() { Reset(); }
  void Reset();
  void Update(const void *data, size_t size);
  void Final(uint8_t out[16]);

 private:
  void Block(const uint8_t *p);
  uint32_t a_, b_, c_, d_;
  uint64_t length_;
  uint8_t buffer_[64];
  size_t used_;
};

class AssetCheck {
 public:
  enum class State { kIdle, kNoList, kRunning, kDone };
  static constexpr const char *kListName = "fnxf_xiii_2_hashes.txt";

  // Reads root/kListName: kRunning with its files, or kNoList (no list, or no line in it with a hash).
  void Start(const std::string &root);
  // Hashes for about budget_ms milliseconds (at least one read); kDone after the last file.
  void Step(double budget_ms);
  // Back to kIdle, the results dropped (B while it runs).
  void Cancel();

  State state() const { return state_; }
  size_t FileCount() const { return entries_.size(); }
  size_t FilesDone() const { return next_; }
  // The file being read and how far (0-100), while kRunning.
  const std::string &CurrentFile() const;
  int CurrentPercent() const;

  // Paths as the list has them, in its order.
  std::vector<std::string> correct, wrong, missing;

 private:
  struct Entry {
    std::string path;
    uint8_t md5[16];
  };
  void FinishFile(bool read_ok);
  void Release();

  State state_ = State::kIdle;
  std::string root_;
  std::vector<Entry> entries_;
  size_t next_ = 0;
  NxFile file_;
  bool open_ = false;
  int64_t offset_ = 0, size_ = 0;
  Md5 md5_;
  std::vector<uint8_t> buffer_;
};

}  // namespace renut::nxs
