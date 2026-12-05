// fnxf_xiii_2 (2026-12-05): asset_check.h.
#include "renut_engine/gpu/nx_shaders/asset_check.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace renut::nxs {

// ---- MD5 (RFC 1321)

namespace {
constexpr uint32_t kSine[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
};
constexpr uint8_t kShift[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                                4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
inline uint32_t Rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
}  // namespace

void Md5::Reset() {
  a_ = 0x67452301;
  b_ = 0xefcdab89;
  c_ = 0x98badcfe;
  d_ = 0x10325476;
  length_ = 0;
  used_ = 0;
}

void Md5::Block(const uint8_t *p) {
  uint32_t m[16];
  for (int i = 0; i < 16; i++)
    m[i] = uint32_t(p[i * 4]) | uint32_t(p[i * 4 + 1]) << 8 | uint32_t(p[i * 4 + 2]) << 16 | uint32_t(p[i * 4 + 3]) << 24;
  uint32_t a = a_, b = b_, c = c_, d = d_;
  for (int i = 0; i < 64; i++) {
    uint32_t f;
    int g;
    if (i < 16) {
      f = (b & c) | (~b & d);
      g = i;
    } else if (i < 32) {
      f = (d & b) | (~d & c);
      g = (5 * i + 1) & 15;
    } else if (i < 48) {
      f = b ^ c ^ d;
      g = (3 * i + 5) & 15;
    } else {
      f = c ^ (b | ~d);
      g = (7 * i) & 15;
    }
    const uint32_t t = d;
    d = c;
    c = b;
    b = b + Rotl(a + f + kSine[i] + m[g], kShift[i]);
    a = t;
  }
  a_ += a;
  b_ += b;
  c_ += c;
  d_ += d;
}

void Md5::Update(const void *data, size_t size) {
  const uint8_t *p = static_cast<const uint8_t *>(data);
  length_ += size;
  if (used_) {
    const size_t take = std::min(size, sizeof(buffer_) - used_);
    std::memcpy(buffer_ + used_, p, take);
    used_ += take;
    p += take;
    size -= take;
    if (used_ < sizeof(buffer_))
      return;
    Block(buffer_);
    used_ = 0;
  }
  for (; size >= 64; p += 64, size -= 64)
    Block(p);
  std::memcpy(buffer_, p, size);
  used_ = size;
}

void Md5::Final(uint8_t out[16]) {
  const uint64_t bits = length_ * 8;
  static const uint8_t kPad[64] = {0x80};
  const size_t pad = used_ < 56 ? 56 - used_ : 120 - used_;
  Update(kPad, pad);
  uint8_t len[8];
  for (int i = 0; i < 8; i++)
    len[i] = uint8_t(bits >> (8 * i));
  Update(len, 8);
  const uint32_t words[4] = {a_, b_, c_, d_};
  for (int i = 0; i < 16; i++)
    out[i] = uint8_t(words[i / 4] >> (8 * (i % 4)));
  Reset();
}

// ---- the check

namespace {
constexpr size_t kChunk = 4u << 20;  // read 4 MB at a time

int HexDigit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}
}  // namespace

void AssetCheck::Release() {
  file_.Close();
  open_ = false;
  std::vector<uint8_t>().swap(buffer_);
}

void AssetCheck::Cancel() {
  Release();
  entries_.clear();
  correct.clear();
  wrong.clear();
  missing.clear();
  next_ = 0;
  state_ = State::kIdle;
}

void AssetCheck::Start(const std::string &root) {
  Cancel();
  root_ = root;
  NxFile list;
  std::string text;
  if (list.OpenRead(root + "/" + kListName)) {
    const int64_t size = list.Size();
    if (size > 0) {
      text.resize(size_t(size));
      if (!list.Read(0, text.data(), text.size()))
        text.clear();
    }
  }
  for (size_t at = 0; at < text.size();) {
    size_t nl = text.find('\n', at);
    if (nl == std::string::npos)
      nl = text.size();
    std::string line = text.substr(at, nl - at);
    at = nl + 1;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
      line.pop_back();
    if (line.size() < 34 || line[0] == '#')
      continue;
    Entry e;
    bool ok = true;
    for (int i = 0; i < 16 && ok; i++) {
      const int hi = HexDigit(line[i * 2]), lo = HexDigit(line[i * 2 + 1]);
      ok = hi >= 0 && lo >= 0;
      e.md5[i] = uint8_t(hi << 4 | lo);
    }
    if (!ok || (line[32] != ' ' && line[32] != '\t'))
      continue;
    size_t p = 33;
    while (p < line.size() && (line[p] == ' ' || line[p] == '\t'))
      p++;
    if (p < line.size() && line[p] == '*')
      p++;
    std::string path = line.substr(p);
    for (char &c : path)
      if (c == '\\')
        c = '/';
    for (size_t s = path.find("//"); s != std::string::npos; s = path.find("//"))
      path.erase(s, 1);
    while (path.rfind("./", 0) == 0)
      path.erase(0, 2);
    while (!path.empty() && path[0] == '/')
      path.erase(0, 1);
    if (path.empty())
      continue;
    e.path = std::move(path);
    entries_.push_back(std::move(e));
  }
  if (entries_.empty()) {
    state_ = State::kNoList;
    return;
  }
  buffer_.resize(kChunk);
  state_ = State::kRunning;
}

void AssetCheck::FinishFile(bool read_ok) {
  const Entry &e = entries_[next_];
  uint8_t sum[16];
  md5_.Final(sum);
  (read_ok && std::memcmp(sum, e.md5, 16) == 0 ? correct : wrong).push_back(e.path);
  file_.Close();
  open_ = false;
  next_++;
}

void AssetCheck::Step(double budget_ms) {
  if (state_ != State::kRunning)
    return;
  const auto start = std::chrono::steady_clock::now();
  do {
    if (next_ >= entries_.size()) {
      Release();
      state_ = State::kDone;
      return;
    }
    if (!open_) {
      const Entry &e = entries_[next_];
      if (!file_.OpenRead(root_ + "/" + e.path)) {
        missing.push_back(e.path);
        next_++;
        continue;
      }
      open_ = true;
      offset_ = 0;
      size_ = file_.Size();
      md5_.Reset();
      if (size_ < 0) {
        FinishFile(false);
        continue;
      }
    }
    if (offset_ >= size_) {
      FinishFile(true);
      continue;
    }
    const size_t want = size_t(std::min<int64_t>(int64_t(buffer_.size()), size_ - offset_));
    if (!file_.Read(offset_, buffer_.data(), want)) {
      FinishFile(false);
      continue;
    }
    md5_.Update(buffer_.data(), want);
    offset_ += int64_t(want);
  } while (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() < budget_ms);
}

const std::string &AssetCheck::CurrentFile() const {
  static const std::string kNone;
  return state_ == State::kRunning && next_ < entries_.size() ? entries_[next_].path : kNone;
}

int AssetCheck::CurrentPercent() const {
  if (!open_ || size_ <= 0)
    return 0;
  return int(offset_ * 100 / size_);
}

}  // namespace renut::nxs
