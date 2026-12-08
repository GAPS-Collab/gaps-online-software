#ifndef GAPSPARSERS_H_INCLUDED
#define GAPSPARSERS_H_INCLUDED

#include "gondola_typedefs.hpp"

namespace gondola {
  /// Allow to write f16 to a bytestream.
  /// The half type is used in TofHit to save 
  /// telemetry bandwidth
  auto f32_to_f16_le_bytes(f32 value) -> Vec<u8>; 

  /// Reverse-parse a u16 a la rust's built in 
  /// u16::to_le_bytes
  auto to_le_bytes(u16 number) -> Vec<u8>;

  /// Reverse-parse a u32 a la rust's built in 
  /// u32::to_le_bytes
  auto to_le_bytes(u32 number) -> Vec<u8>;
  
  /// Reverse-parse a u64 a la rust's built in 
  /// u64::to_le_bytes
  auto to_le_bytes(u64 number) -> Vec<u8>;
  
  /// Reverse-parse a f32 a la rust's built in 
  /// f32::to_le_bytes
  auto to_le_bytes(f32 number) -> Vec<u8>;
  
  /// Reverse-parse a f64 a la rust's built in 
  /// f64::to_le_bytes
  auto to_le_bytes(f64 number) -> Vec<u8>;
  
  /// Reverse-parse a i32 a la rust's built in 
  /// f32::to_le_bytes
  auto to_le_bytes(i32 number) -> Vec<u8>;

  template<typename T>
  Vec<T> slice(const Vec<T>& vec, usize start, usize end) {
    if (start >= vec.size()) {
      return Vec<T>();  // Return an empty vector if start is out of range
    }
    end = std::min(end, vec.size());  // Clamp the end index to the vector size
    return Vec<T>(vec.begin() + start, vec.begin() + end);
  }

  template<typename T> 
  void bytestream_extend(Vec<u8>& vec, T number) { 
    Vec<u8> number_bytes = to_le_bytes(number);
    vec.reserve(vec.size() + number_bytes.size());
    vec.insert(vec.end(), number_bytes.begin(), number_bytes.end());
  }

  /// Special version to write half type from f32
  auto bytestream_extend_f32tof16(Vec<u8>& vec, f32 number) -> void;

  bool parse_bool(const Vec<u8> &bytestream, usize &pos);
  
  /// get an unsigned char from a vector of bytes, advancing pos by 1
  u8 parse_u8(const Vec<u8> &bytestream,
              usize &pos);
  
  /// get an unsigned short from a vector of bytes, advancing pos by 2
  u16 parse_u16(const Vec<u8> &bytestream,
                usize &pos);
 
  /// get a f16 ("half float") from a vector of bytes, advancing pos by 2
  ///
  /// NOTE - this will actually convert the result to the more common
  /// f32 directly
  f32 parse_f16(const Vec<u8> &bytestream,
                usize &pos);

  /// get an unsigned 32bit int from a vector of bytes, advancing pos by 4
  u32 parse_u32(const Vec<u8> &bytestream,
                usize &pos);
  
  /// get an unsigned long64 from a vector of bytes, advancing pos by 8
  u64 parse_u64(const Vec<u8> &bytestream,
                usize &pos);
  
  /// get a signed 32bit int from a vector of bytes, advancing pos by 4
  i32 parse_i32(const Vec<u8> &bytestream,
                usize &pos);
  
  /// get a signed float32 from a vector of bytes, advancning pos by 4
  f32 parse_f32(const Vec<u8> &bytestream,
                usize &pos);
  
  /// get a signed long float (64) from a vector of bytes, advancing pos by 8
  f64 parse_f64(const Vec<u8> &bytestream,
                usize &pos);
  

  /// custom string parser. This is only used for 
  /// CRFrame's index. The actual byte content of 
  /// the string needs to be prefixed with its 
  /// 16bit length
  std::string parse_string(const Vec<u8> &bytestream,
                           usize &pos);
}
#endif
