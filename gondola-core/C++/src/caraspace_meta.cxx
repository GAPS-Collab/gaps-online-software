// This file is part of gaps-online-software and published
// under the GPLv3 license
//
// Caraspace meta information: CRFrameHeader and CRFileSummary
// ("footer"). The rust library is the reference, see
// io/caraspace/frame_header.rs and io/caraspace/file_summary.rs

#include <format>
#include <algorithm>

#include "spdlog/spdlog.h"

#include "io/parsers.h"
#include "caraspace.hpp"

namespace g = gondola;

using namespace result;

//--------------------------------------------------

auto g::CRFrameHeader::add_datasource(g::GapsDataSource source) -> void {
  if (std::find(data_sources.begin(), data_sources.end(), source) != data_sources.end()) {
    spdlog::debug("Data source {} is already present in this frame, not adding it again!", static_cast<u8>(source));
    return;
  }
  data_sources.push_back(source);
}

//--------------------------------------------------

auto g::CRFrameHeader::to_bytestream() const -> Vec<u8> {
  Vec<u8> stream;
  stream.reserve(FIXED_SIZE + data_sources.size());
  g::bytestream_extend(stream, HEAD);
  stream.push_back(version);
  stream.push_back(static_cast<u8>(is_event));
  g::bytestream_extend(stream, run_id);
  g::bytestream_extend(stream, event_id);
  g::bytestream_extend(stream, frame_id);
  stream.push_back(static_cast<u8>(frame_type));
  // the number of sources is stored as u8
  if (data_sources.size() > 255) {
    spdlog::error("Too many data sources ({}), only the first 255 will be serialized!", data_sources.size());
  }
  usize n_sources = std::min(data_sources.size(), (usize)255);
  stream.push_back(static_cast<u8>(n_sources));
  for (usize k=0; k<n_sources; k++) {
    stream.push_back(static_cast<u8>(data_sources[k]));
  }
  g::bytestream_extend(stream, TAIL);
  return stream;
}

//--------------------------------------------------

auto g::CRFrameHeader::from_bytestream(const Vec<u8> &stream, usize &pos)
  -> Result<g::CRFrameHeader, g::IOError> {
  using EK = g::IOError::ErrorKind;
  if (stream.size() < pos + FIXED_SIZE) {
    return Err(g::IOError(EK::StreamTooShort, "CRFrameHeader: stream too short"));
  }
  u16 head = g::parse_u16(stream, pos);
  if (head != HEAD) {
    auto msg = std::format("CRFrameHeader: got wrong head bytes {} instead of {}!", head, HEAD);
    spdlog::error(msg);
    return Err(g::IOError(EK::WrongHeaderBytes, msg));
  }
  CRFrameHeader header;
  header.version    = g::parse_u8 (stream, pos);
  header.is_event   = g::parse_u8 (stream, pos) != 0;
  header.run_id     = g::parse_u16(stream, pos);
  header.event_id   = g::parse_u32(stream, pos);
  header.frame_id   = g::parse_u32(stream, pos);
  header.frame_type = static_cast<g::CRFrameType>(g::parse_u8(stream, pos));
  usize n_sources   = g::parse_u8 (stream, pos);
  if (stream.size() < pos + n_sources + 2) {
    return Err(g::IOError(EK::StreamTooShort, "CRFrameHeader: stream too short for the data sources"));
  }
  for (usize k=0; k<n_sources; k++) {
    header.data_sources.push_back(static_cast<g::GapsDataSource>(g::parse_u8(stream, pos)));
  }
  u16 tail = g::parse_u16(stream, pos);
  if (tail != TAIL) {
    auto msg = std::format("CRFrameHeader: got wrong tail bytes {} instead of {}!", tail, TAIL);
    spdlog::error(msg);
    return Err(g::IOError(EK::WrongTailBytes, msg));
  }
  return Ok(header);
}

//--------------------------------------------------

auto g::CRFrameHeader::to_string() const -> std::string {
  std::string repr = std::format("<CRFrameHeader (version:{}) [{}]:", version, static_cast<u8>(frame_type));
  repr += std::format("\n  Frame id // Run/Event id: {} // {}/{}", frame_id, run_id, event_id);
  if (data_sources.size() > 0) {
    repr += "\n  data sources : [";
    for (auto const &k : data_sources) {
      repr += std::format(" {} ", static_cast<u8>(k));
    }
    repr += "]";
  }
  repr += ">";
  return repr;
}

//--------------------------------------------------

auto g::CRFileSummary::n_missing() const -> u64 {
  u64 n = 0;
  for (auto const &gap : missing_evid) {
    n += gap.second;
  }
  return n;
}

//--------------------------------------------------

auto g::CRFileSummary::to_footer() const -> Vec<u8> {
  // footer_len has a fixed width, so its value does
  // not change the size of the footer
  auto summary       = *this;
  summary.footer_len = 0;
  CRFrameObject fobj;
  fobj.version       = 0;
  fobj.ftype         = CRFrameObjectType::CRFileSummary;
  fobj.payload       = summary.to_bytestream();
  CRFrame frame;
  frame.put_fobject(fobj, CRFILESUMMARY_NAME);
  summary.footer_len = frame.to_bytestream().size();
  fobj.payload       = summary.to_bytestream();
  CRFrame footer;
  footer.put_fobject(fobj, CRFILESUMMARY_NAME);
  return footer.to_bytestream();
}

//--------------------------------------------------

auto g::CRFileSummary::footer_len_from_trailer(const Vec<u8> &trailer) -> Option<u64> {
  if (trailer.size() < TRAILER_SIZE) {
    return None;
  }
  usize start = trailer.size() - TRAILER_SIZE;
  for (usize k=0; k<4; k++) {
    if (trailer[start + k] != CRFILESUMMARY_MAGIC[k]) {
      return None;
    }
  }
  for (usize k=12; k<18; k++) {
    if (trailer[start + k] != 0x55) {
      return None;
    }
  }
  usize pos      = start + 4;
  u64 footer_len = g::parse_u64(trailer, pos);
  if (footer_len < FIXED_SIZE) {
    return None;
  }
  return Some(footer_len);
}

//--------------------------------------------------

auto g::CRFileSummary::to_bytestream() const -> Vec<u8> {
  usize n_sources = std::min(data_sources.size(), (usize)255);
  Vec<u8> stream;
  stream.reserve(FIXED_SIZE + n_sources + 8*missing_evid.size());
  g::bytestream_extend(stream, HEAD);
  stream.push_back(version);
  g::bytestream_extend(stream, run_id);
  g::bytestream_extend(stream, subrun);
  g::bytestream_extend(stream, n_frames);
  g::bytestream_extend(stream, min_evid);
  g::bytestream_extend(stream, max_evid);
  g::bytestream_extend(stream, first_gcutime);
  g::bytestream_extend(stream, last_gcutime);
  g::bytestream_extend(stream, first_gpstime);
  g::bytestream_extend(stream, last_gpstime);
  if (data_sources.size() > 255) {
    spdlog::error("Too many data sources ({}), only the first 255 will be serialized!", data_sources.size());
  }
  stream.push_back(static_cast<u8>(n_sources));
  for (usize k=0; k<n_sources; k++) {
    stream.push_back(static_cast<u8>(data_sources[k]));
  }
  g::bytestream_extend(stream, (u32)missing_evid.size());
  for (auto const &[first, count] : missing_evid) {
    g::bytestream_extend(stream, first);
    g::bytestream_extend(stream, count);
  }
  stream.insert(stream.end(), CRFILESUMMARY_MAGIC.begin(), CRFILESUMMARY_MAGIC.end());
  g::bytestream_extend(stream, footer_len);
  g::bytestream_extend(stream, TAIL);
  return stream;
}

//--------------------------------------------------

auto g::CRFileSummary::from_bytestream(const Vec<u8> &stream, usize &pos)
  -> Result<g::CRFileSummary, g::IOError> {
  using EK = g::IOError::ErrorKind;
  if (stream.size() < pos + FIXED_SIZE) {
    return Err(g::IOError(EK::StreamTooShort, "CRFileSummary: stream too short"));
  }
  u16 head = g::parse_u16(stream, pos);
  if (head != HEAD) {
    auto msg = std::format("CRFileSummary: got wrong head bytes {} instead of {}!", head, HEAD);
    spdlog::error(msg);
    return Err(g::IOError(EK::WrongHeaderBytes, msg));
  }
  CRFileSummary summary;
  summary.version       = g::parse_u8 (stream, pos);
  summary.run_id        = g::parse_u32(stream, pos);
  summary.subrun        = g::parse_u64(stream, pos);
  summary.n_frames      = g::parse_u32(stream, pos);
  summary.min_evid      = g::parse_u32(stream, pos);
  summary.max_evid      = g::parse_u32(stream, pos);
  summary.first_gcutime = g::parse_f64(stream, pos);
  summary.last_gcutime  = g::parse_f64(stream, pos);
  summary.first_gpstime = g::parse_f64(stream, pos);
  summary.last_gpstime  = g::parse_f64(stream, pos);
  usize n_sources       = g::parse_u8 (stream, pos);
  // the n_gaps field and everything after it
  if (stream.size() < pos + n_sources + 4 + 4 + 8 + 2) {
    return Err(g::IOError(EK::StreamTooShort, "CRFileSummary: stream too short for the data sources"));
  }
  for (usize k=0; k<n_sources; k++) {
    summary.data_sources.push_back(static_cast<g::GapsDataSource>(g::parse_u8(stream, pos)));
  }
  usize n_gaps = g::parse_u32(stream, pos);
  if (stream.size() < pos + 8*n_gaps + 4 + 8 + 2) {
    return Err(g::IOError(EK::StreamTooShort, "CRFileSummary: stream too short for the missing event ids"));
  }
  for (usize k=0; k<n_gaps; k++) {
    u32 first = g::parse_u32(stream, pos);
    u32 count = g::parse_u32(stream, pos);
    if (count == 0) {
      auto msg = std::format("CRFileSummary: found a gap of 0 missing event ids at event id {}!", first);
      spdlog::error(msg);
      return Err(g::IOError(EK::EventHeaderCorrupt, msg));
    }
    summary.missing_evid.push_back(std::make_pair(first, count));
  }
  for (usize k=0; k<4; k++) {
    if (stream[pos + k] != CRFILESUMMARY_MAGIC[k]) {
      auto msg = std::string("CRFileSummary: got wrong magic bytes!");
      spdlog::error(msg);
      return Err(g::IOError(EK::WrongDelimiter, msg));
    }
  }
  pos += 4;
  summary.footer_len = g::parse_u64(stream, pos);
  u16 tail = g::parse_u16(stream, pos);
  if (tail != TAIL) {
    auto msg = std::format("CRFileSummary: got wrong tail bytes {} instead of {}!", tail, TAIL);
    spdlog::error(msg);
    return Err(g::IOError(EK::WrongTailBytes, msg));
  }
  return Ok(summary);
}

//--------------------------------------------------

auto g::CRFileSummary::to_string() const -> std::string {
  std::string repr = std::format("<CRFileSummary (version:{}):", version);
  repr += std::format("\n  Run/Subrun   : {}/{}", run_id, subrun);
  repr += std::format("\n  Frames       : {}", n_frames);
  if (n_frames > 0) {
    repr += std::format("\n  Event ids    : {} - {}", min_evid, max_evid);
  }
  repr += std::format("\n  GCU time     : {} - {}", first_gcutime, last_gcutime);
  repr += std::format("\n  GPS time     : {} - {}", first_gpstime, last_gpstime);
  repr += std::format("\n  Missing      : {} event ids in {} gaps", n_missing(), missing_evid.size());
  if (data_sources.size() > 0) {
    repr += "\n  Data sources : [";
    for (auto const &k : data_sources) {
      repr += std::format(" {} ", static_cast<u8>(k));
    }
    repr += "]";
  }
  repr += ">";
  return repr;
}
