#pragma once

#include <array>
#include <string_view>
#include <optional>
#include <cstdint>
#include <charconv>

namespace fix44 {
constexpr char kSoh{'\x01'};
constexpr std::size_t kMaxFields{64};

struct FieldView {
  int tag{0};
  std::string_view value;
};

struct FixMessageView {
  std::array<FieldView, kMaxFields> fields{};
  std::size_t field_count{0};
  std::string_view msg_type;       // Tag 35
  std::string_view sender_comp_id; // Tag 49
  std::string_view target_comp_id; // Tag 56
  std::string_view cl_ord_id;      // Tag 11
  std::string_view symbol;         // Tag 55
  bool checksum_valid{false};

  [[nodiscard]] std::optional<std::string_view>
  find(int target_tag) const noexcept {
    for (std::size_t i{0}; i < field_count; i++) {
      if (fields[i].tag == target_tag) {
	return fields[i].value;
      }
    }
    return std::nullopt;
  }
};

inline bool verify_checksum(std::string_view raw,
                            std::string_view checksum_str) noexcept {
  // Checksum (Tag 10) is the sum of all bytes before '10=' modulo 256,
  // formated as 3 digits
  const auto tag10_pos{raw.rfind("\x01""10=")};
  if (tag10_pos == std::string_view::npos) {
    return false;
  }
  const std::size_t sum_end{tag10_pos + 1}; // include preceding SOH
  std::uint32_t sum{0};
  for (std::size_t i{0}; i < sum_end; i++) {
    sum += static_cast<unsigned char>(raw[i]);
  }
  const unsigned int expected{sum % 256U};

  unsigned int actual{999U};
  auto [ptr, err]{std::from_chars(
      checksum_str.data(), checksum_str.data() + checksum_str.size(), actual)};

  return err == std::errc{} &&
         ptr == checksum_str.data() + checksum_str.size() && actual == expected;
}

inline bool parse_message_zero_copy(std::string_view msg,
                                    FixMessageView& out) noexcept {
  out = FixMessageView{};
  std::size_t pos{0};
  std::optional<std::string_view> checksum_val;

  while (pos < msg.size()) {
    const std::size_t eq_pos{msg.find("=", pos)};
    if (eq_pos == std::string_view::npos) {
      return false;
    }

    int tag{0};
    auto [t_ptr,
          t_err]{std::from_chars(msg.data() + pos, msg.data() + eq_pos, tag)};
    if (t_err != std::errc{} || t_ptr != msg.data() + eq_pos) {
      return false;
    }

    const std::size_t val_start{eq_pos + 1};
    const std::size_t soh_pos{msg.find(kSoh, val_start)};
    if (soh_pos == std::string_view::npos) {
      return false;
    }

    const std::string_view val{msg.substr(val_start, soh_pos - val_start)};

    if (out.field_count < kMaxFields) {
      out.fields[out.field_count++] = FieldView{tag, val};
    }

    // TODO: Consider using enums instead, for better readability
    switch (tag) {
    case 35:
      out.msg_type = val;
      break;
    case 49:
      out.sender_comp_id = val;
      break;
    case 56:
      out.target_comp_id = val;
      break;
    case 11:
      out.cl_ord_id = val;
      break;
    case 55:
      out.symbol = val;
      break;
    case 10:
      checksum_val = val;
      break;
    default:
      break;
    }
    pos = soh_pos + 1;
  }

  if (checksum_val.has_value()) {
    out.checksum_valid = verify_checksum(msg, *checksum_val);
  }
  return !out.msg_type.empty();
}

} // namespace fix44

