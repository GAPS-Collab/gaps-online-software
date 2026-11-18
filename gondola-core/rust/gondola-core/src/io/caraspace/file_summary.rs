//! Caraspace I/O system - the file summary ("footer")
//!
// The following file is part of gaps-online-software and published
// under the GPLv3 license

use crate::prelude::*;

//---------------------------------------------------

/// The name under which the CRFileSummary is stored
/// in the footer frame
pub const CRFILESUMMARY_NAME : &str = "file_summary";

/// Marks the end of a file which has a footer.
/// (Does not contain 0xAA, so it can not be mistaken
/// for the beginning of a frame)
pub const CRFILESUMMARY_MAGIC : [u8;4] = *b"CRFS";

//---------------------------------------------------

/// Meta information about a whole caraspace file.
///
/// The summary is stored in the last frame of a file
/// (the "footer"), so that it can be written when the
/// file is closed, without going back to the beginning
/// of the file.
///
/// Every file with a footer ends with the same 18 bytes:
///
/// `magic (4) | footer_len (8) | TAIL (2) | CRFrameObject TAIL (2) | CRFrame TAIL (2)`
///
/// so the footer can be found by reading the last 18 bytes
/// of a file and jumping back footer_len bytes.
#[derive(Debug, Clone, PartialEq)]
#[cfg_attr(feature="pybindings", pyclass)]
pub struct CRFileSummary {
  /// The version of the summary, needs to be compatible
  /// with CRReader/Writer
  pub version       : u8,
  /// Run id of the frames in this file
  pub run_id        : u32,
  /// Subrun id (number of the file within the run)
  pub subrun        : u64,
  /// Number of frames in this file, including empty
  /// frames, but without the footer frame itself
  pub n_frames      : u32,
  /// Smallest event id in this file (only meaningful if
  /// n_frames > 0)
  pub min_evid      : u32,
  /// Largest event id in this file (only meaningful if
  /// n_frames > 0)
  pub max_evid      : u32,
  /// GCU time of the first frame with a timestamp
  /// (0 if there is none)
  pub first_gcutime : f64,
  /// GCU time of the last frame with a timestamp
  /// (0 if there is none)
  pub last_gcutime  : f64,
  /// GPS time of the first frame with a GPS timestamp
  /// (0 if there is none)
  pub first_gpstime : f64,
  /// GPS time of the last frame with a GPS timestamp
  /// (0 if there is none)
  pub last_gpstime  : f64,
  /// All data sources which appear in the frames of
  /// this file
  pub data_sources  : Vec<GapsDataSource>,
  /// Clusters of missing event ids, filled by empty frames:
  /// (first missing event id, number of missing ids)
  pub missing_evid  : Vec<(u32, u32)>,
  /// Size of the whole footer frame in bytes. Set when
  /// the footer is created (see to_footer)
  pub footer_len    : u64,
}

impl CRFileSummary {

  /// The last bytes of a file with a footer:
  /// magic, footer_len and three tails
  pub const TRAILER_SIZE : usize = 4 + 8 + 2 + 2 + 2;

  /// Serialized size without data sources and gaps,
  /// including HEAD and TAIL
  const FIXED_SIZE : usize = 2 + 1 + 4 + 8 + 4 + 4 + 4 + 8 + 8 + 8 + 8 + 1 + 4 + 4 + 8 + 2;

  pub fn new() -> Self {
    Self {
      version       : 0,
      run_id        : 0,
      subrun        : 0,
      n_frames      : 0,
      min_evid      : 0,
      max_evid      : 0,
      first_gcutime : 0.0,
      last_gcutime  : 0.0,
      first_gpstime : 0.0,
      last_gpstime  : 0.0,
      data_sources  : Vec::<GapsDataSource>::new(),
      missing_evid  : Vec::<(u32, u32)>::new(),
      footer_len    : 0,
    }
  }

  /// The total number of missing event ids
  pub fn n_missing(&self) -> u64 {
    self.missing_evid.iter().map(|gap| gap.1 as u64).sum()
  }

  /// The complete footer frame, ready to be appended
  /// to a file. footer_len is set to its size.
  pub fn to_footer(&self) -> Vec<u8> {
    // footer_len has a fixed width, so its value does
    // not change the size of the footer
    let mut summary    = self.clone();
    summary.footer_len = 0;
    let mut frame      = CRFrame::new();
    frame.put(summary.clone(), CRFILESUMMARY_NAME);
    summary.footer_len = frame.to_bytestream().len() as u64;
    let mut frame      = CRFrame::new();
    frame.put(summary, CRFILESUMMARY_NAME);
    frame.to_bytestream()
  }

  /// Check the last bytes of a file for a footer
  ///
  /// # Arguments:
  ///   * trailer : The last TRAILER_SIZE (or more) bytes of a file
  ///
  /// # Returns:
  ///   The size of the footer frame (the footer starts footer_len bytes
  ///   before the end of the file), or None if the file does not have
  ///   a footer
  pub fn footer_len_from_trailer(trailer : &[u8]) -> Option<u64> {
    if trailer.len() < Self::TRAILER_SIZE {
      return None;
    }
    let tr = &trailer[trailer.len() - Self::TRAILER_SIZE..];
    if tr[0..4] != CRFILESUMMARY_MAGIC {
      return None;
    }
    if tr[12..18].iter().any(|b| *b != 0x55) {
      return None;
    }
    let footer_len = parse_u64(&tr[4..12].to_vec(), &mut 0);
    if footer_len < Self::FIXED_SIZE as u64 {
      return None;
    }
    Some(footer_len)
  }
}

impl Default for CRFileSummary {
  fn default() -> Self {
    Self::new()
  }
}

impl fmt::Display for CRFileSummary {
  fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
    let mut repr = format!("<CRFileSummary (version:{}):", self.version);
    repr += &(format!("\n  Run/Subrun   : {}/{}", self.run_id, self.subrun));
    repr += &(format!("\n  Frames       : {}", self.n_frames));
    if self.n_frames > 0 {
      repr += &(format!("\n  Event ids    : {} - {}", self.min_evid, self.max_evid));
    }
    repr += &(format!("\n  GCU time     : {} - {}", self.first_gcutime, self.last_gcutime));
    repr += &(format!("\n  GPS time     : {} - {}", self.first_gpstime, self.last_gpstime));
    repr += &(format!("\n  Missing      : {} event ids in {} gaps", self.n_missing(), self.missing_evid.len()));
    if self.data_sources.len() > 0 {
      repr += "\n  Data sources : [";
      for k in &self.data_sources {
        repr += &(format!(" {} ", k));
      }
      repr += "]";
    }
    repr += ">";
    write!(f, "{}", repr)
  }
}

//---------------------------------------------------

impl Serialization for CRFileSummary {

  /// Decode a CRFileSummary from a bytestream
  ///
  /// Layout (little endian):
  ///   HEAD (2) | version (1) | run_id (4) | subrun (8) | n_frames (4) |
  ///   min_evid (4) | max_evid (4) | first_gcutime (8) | last_gcutime (8) |
  ///   first_gpstime (8) | last_gpstime (8) |
  ///   n_sources (1) | sources (n_sources) |
  ///   n_gaps (4) | gaps (n_gaps x (first u32, count u32)) |
  ///   magic (4) | footer_len (8) | TAIL (2)
  fn from_bytestream(stream : &Vec<u8>,
                     pos    : &mut usize)
    -> Result<Self, SerializationError> {
    if stream.len() < *pos + Self::FIXED_SIZE {
      return Err(SerializationError::StreamTooShort);
    }
    let head = parse_u16(stream, pos);
    if head != Self::HEAD {
      error!("Got wrong head bytes! Found {} instead of {}", head, Self::HEAD);
      return Err(SerializationError::HeadInvalid);
    }
    let mut summary       = Self::new();
    summary.version       = parse_u8 (stream, pos);
    summary.run_id        = parse_u32(stream, pos);
    summary.subrun        = parse_u64(stream, pos);
    summary.n_frames      = parse_u32(stream, pos);
    summary.min_evid      = parse_u32(stream, pos);
    summary.max_evid      = parse_u32(stream, pos);
    summary.first_gcutime = parse_f64(stream, pos);
    summary.last_gcutime  = parse_f64(stream, pos);
    summary.first_gpstime = parse_f64(stream, pos);
    summary.last_gpstime  = parse_f64(stream, pos);
    let n_sources         = parse_u8 (stream, pos) as usize;
    // the n_gaps field and everything after it
    if stream.len() < *pos + n_sources + 4 + 4 + 8 + 2 {
      return Err(SerializationError::StreamTooShort);
    }
    for _ in 0..n_sources {
      summary.data_sources.push(GapsDataSource::from(parse_u8(stream, pos)));
    }
    let n_gaps = parse_u32(stream, pos) as usize;
    if stream.len() < *pos + 8*n_gaps + 4 + 8 + 2 {
      return Err(SerializationError::StreamTooShort);
    }
    for _ in 0..n_gaps {
      let first = parse_u32(stream, pos);
      let count = parse_u32(stream, pos);
      if count == 0 {
        error!("Found a gap of 0 missing event ids at event id {}!", first);
        return Err(SerializationError::InvalidByte);
      }
      summary.missing_evid.push((first, count));
    }
    if stream[*pos..*pos + 4] != CRFILESUMMARY_MAGIC {
      error!("Got wrong magic bytes {:?}, expected {:?}!", &stream[*pos..*pos + 4], CRFILESUMMARY_MAGIC);
      return Err(SerializationError::InvalidByte);
    }
    *pos += 4;
    summary.footer_len = parse_u64(stream, pos);
    let tail = parse_u16(stream, pos);
    if tail != Self::TAIL {
      error!("Got wrong tail bytes! Found {} instead of {}", tail, Self::TAIL);
      return Err(SerializationError::TailInvalid);
    }
    Ok(summary)
  }

  /// Encode a CRFileSummary to a bytestream
  fn to_bytestream(&self) -> Vec<u8> {
    let n_sources  = self.data_sources.len().min(u8::MAX as usize);
    let mut stream = Vec::<u8>::with_capacity(Self::FIXED_SIZE + n_sources + 8*self.missing_evid.len());
    stream.extend_from_slice(&Self::HEAD.to_le_bytes());
    stream.push(self.version);
    stream.extend_from_slice(&self.run_id.to_le_bytes());
    stream.extend_from_slice(&self.subrun.to_le_bytes());
    stream.extend_from_slice(&self.n_frames.to_le_bytes());
    stream.extend_from_slice(&self.min_evid.to_le_bytes());
    stream.extend_from_slice(&self.max_evid.to_le_bytes());
    stream.extend_from_slice(&self.first_gcutime.to_le_bytes());
    stream.extend_from_slice(&self.last_gcutime.to_le_bytes());
    stream.extend_from_slice(&self.first_gpstime.to_le_bytes());
    stream.extend_from_slice(&self.last_gpstime.to_le_bytes());
    if self.data_sources.len() > u8::MAX as usize {
      error!("Too many data sources ({}), only the first {} will be serialized!", self.data_sources.len(), u8::MAX);
    }
    stream.push(n_sources as u8);
    for k in &self.data_sources[0..n_sources] {
      stream.push(*k as u8);
    }
    stream.extend_from_slice(&(self.missing_evid.len() as u32).to_le_bytes());
    for (first, count) in &self.missing_evid {
      stream.extend_from_slice(&first.to_le_bytes());
      stream.extend_from_slice(&count.to_le_bytes());
    }
    stream.extend_from_slice(&CRFILESUMMARY_MAGIC);
    stream.extend_from_slice(&self.footer_len.to_le_bytes());
    stream.extend_from_slice(&Self::TAIL.to_le_bytes());
    stream
  }
}

impl Frameable for CRFileSummary {
  const CRFRAMEOBJECT_TYPE : CRFrameObjectType = CRFrameObjectType::CRFileSummary;
}

//---------------------------------------------------

#[cfg(feature="pybindings")]
#[pymethods]
impl CRFileSummary {

  /// The version of the summary
  #[getter]
  fn get_version(&self) -> u8 {
    self.version
  }

  /// Run id of the frames in this file
  #[getter]
  fn get_run_id(&self) -> u32 {
    self.run_id
  }

  /// Subrun id (number of the file within the run)
  #[getter]
  fn get_subrun(&self) -> u64 {
    self.subrun
  }

  /// Number of frames in this file, including empty frames
  #[getter]
  fn get_n_frames(&self) -> u32 {
    self.n_frames
  }

  /// Smallest event id in this file
  #[getter]
  fn get_min_evid(&self) -> u32 {
    self.min_evid
  }

  /// Largest event id in this file
  #[getter]
  fn get_max_evid(&self) -> u32 {
    self.max_evid
  }

  /// GCU time of the first frame with a timestamp
  #[getter]
  fn get_first_gcutime(&self) -> f64 {
    self.first_gcutime
  }

  /// GCU time of the last frame with a timestamp
  #[getter]
  fn get_last_gcutime(&self) -> f64 {
    self.last_gcutime
  }

  /// GPS time of the first frame with a GPS timestamp
  #[getter]
  fn get_first_gpstime(&self) -> f64 {
    self.first_gpstime
  }

  /// GPS time of the last frame with a GPS timestamp
  #[getter]
  fn get_last_gpstime(&self) -> f64 {
    self.last_gpstime
  }

  /// All data sources which appear in the frames of this file
  #[getter]
  fn get_data_sources(&self) -> Vec<GapsDataSource> {
    self.data_sources.clone()
  }

  /// Clusters of missing event ids as
  /// (first missing event id, number of missing ids)
  #[getter]
  fn get_missing_evid(&self) -> Vec<(u32, u32)> {
    self.missing_evid.clone()
  }

  /// The total number of missing event ids
  #[getter]
  #[pyo3(name="n_missing")]
  fn get_n_missing_py(&self) -> u64 {
    self.n_missing()
  }

  /// Size of the footer frame in bytes
  #[getter]
  fn get_footer_len(&self) -> u64 {
    self.footer_len
  }

  #[cfg(feature="random")]
  #[staticmethod]
  #[pyo3(name="from_random")]
  fn from_random_py() -> Self {
    Self::from_random()
  }
}

#[cfg(feature="pybindings")]
pythonize!(CRFileSummary);

//---------------------------------------------------

#[cfg(feature="random")]
impl FromRandom for CRFileSummary {

  fn from_random() -> Self {
    let mut s       = Self::new();
    let mut rng     = rand::rng();
    s.version       = rng.random::<u8>();
    s.run_id        = rng.random::<u32>();
    s.subrun        = rng.random::<u64>();
    s.n_frames      = rng.random::<u32>();
    s.min_evid      = rng.random::<u32>();
    s.max_evid      = rng.random::<u32>();
    s.first_gcutime = rng.random::<f64>();
    s.last_gcutime  = rng.random::<f64>();
    s.first_gpstime = rng.random::<f64>();
    s.last_gpstime  = rng.random::<f64>();
    for source in GapsDataSource::iter() {
      if rng.random::<bool>() {
        s.data_sources.push(source);
      }
    }
    let n_gaps = rng.random_range(0..20);
    for _ in 0..n_gaps {
      s.missing_evid.push((rng.random::<u32>(), rng.random_range(1..1000)));
    }
    s.footer_len    = rng.random::<u64>();
    s
  }
}

//---------------------------------------------------

#[cfg(test)]
mod tests {
  use super::*;

  #[test]
  #[cfg(feature="random")]
  fn serialize_deserialize_crfilesummary() {
    for _ in 0..100 {
      let s       = CRFileSummary::from_random();
      let stream  = s.to_bytestream();
      assert_eq!(stream.len(), CRFileSummary::FIXED_SIZE + s.data_sources.len() + 8*s.missing_evid.len());
      let mut pos = 0;
      let test    = CRFileSummary::from_bytestream(&stream, &mut pos).unwrap();
      assert_eq!(s, test);
      assert_eq!(pos, stream.len());
    }
  }

  #[test]
  #[cfg(feature="random")]
  fn pack_crfilesummary() {
    for _ in 0..100 {
      let s    = CRFileSummary::from_random();
      let test : CRFileSummary = s.pack().extract().unwrap();
      assert_eq!(s, test);
    }
  }

  #[test]
  #[cfg(feature="random")]
  fn crfilesummary_stream_too_short() {
    let s      = CRFileSummary::from_random();
    let stream = s.to_bytestream();
    for k in 0..stream.len() {
      let short = stream[0..k].to_vec();
      assert!(CRFileSummary::from_bytestream(&short, &mut 0).is_err());
    }
  }

  #[test]
  fn crfilesummary_rejects_wrong_magic_and_empty_gaps() {
    let mut s = CRFileSummary::new();
    s.missing_evid.push((100, 5));
    let good = s.to_bytestream();
    // the magic is right in front of footer_len and TAIL
    let mut stream = good.clone();
    let magic_pos  = stream.len() - 2 - 8 - 4;
    stream[magic_pos] = b'X';
    assert!(CRFileSummary::from_bytestream(&stream, &mut 0).is_err());
    // a gap of 0 missing event ids can not be written by us
    s.missing_evid[0].1 = 0;
    assert!(CRFileSummary::from_bytestream(&s.to_bytestream(), &mut 0).is_err());
  }

  #[test]
  fn crfilesummary_time_fields() {
    // the times are at a fixed position in the stream
    let mut s = CRFileSummary::new();
    s.first_gcutime = 1.0;
    s.last_gcutime  = 2.0;
    s.first_gpstime = 3.0;
    s.last_gpstime  = 4.0;
    let stream = s.to_bytestream();
    // HEAD, version, run_id, subrun, n_frames, min_evid, max_evid
    let mut pos = 2 + 1 + 4 + 8 + 4 + 4 + 4;
    for expected in [1.0, 2.0, 3.0, 4.0] {
      assert_eq!(parse_f64(&stream, &mut pos), expected);
    }
    let test = CRFileSummary::from_bytestream(&stream, &mut 0).unwrap();
    assert_eq!((test.first_gpstime, test.last_gpstime), (3.0, 4.0));
  }

  #[test]
  fn crfilesummary_n_missing() {
    let mut s = CRFileSummary::new();
    s.missing_evid = vec![(1000, 500), (1503, 1)];
    assert_eq!(s.n_missing(), 501);
  }

  #[test]
  #[cfg(feature="random")]
  fn crfilesummary_footer() {
    for _ in 0..100 {
      let s      = CRFileSummary::from_random();
      let footer = s.to_footer();
      // the footer can be found from the last bytes of the file
      let len    = CRFileSummary::footer_len_from_trailer(&footer).unwrap();
      assert_eq!(len as usize, footer.len());
      // the footer is a regular frame
      let frame  = CRFrame::from_bytestream(&footer, &mut 0).unwrap();
      let test   = frame.get::<CRFileSummary>(CRFILESUMMARY_NAME).unwrap();
      assert_eq!(test.footer_len, len);
      let mut expected   = s.clone();
      expected.footer_len = len;
      assert_eq!(test, expected);
    }
  }

  #[test]
  fn crfilesummary_needs_magic_to_be_a_footer() {
    // a regular frame, which ends with a TofPacket, ends with
    // the same three tails 0x5555 as a footer. Without the
    // magic it would be mistaken for one.
    let mut frame = CRFrame::new();
    frame.put(TofPacket::new(), "TofPacket");
    let stream = frame.to_bytestream();
    assert!(stream[stream.len() - 6..].iter().all(|b| *b == 0x55));
    assert_eq!(CRFileSummary::footer_len_from_trailer(&stream), None);
    // too short to be a footer
    assert_eq!(CRFileSummary::footer_len_from_trailer(&stream[stream.len() - 6..]), None);
  }
}
