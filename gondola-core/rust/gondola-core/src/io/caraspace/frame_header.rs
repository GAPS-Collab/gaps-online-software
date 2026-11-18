//! Caraapace I/O system
//!
// The following file is part of gaps-online-software and published 
// under the GPLv3 license

use crate::prelude::*;

//---------------------------------------------------

/// GAPS specific - gaps data source. This can be data 
/// from various disks or telemetry 
/// FIXME - this should go somehwere else  
#[cfg_attr(feature = "pybindings", pyclass(eq, eq_int))]
#[derive(Debug, Copy, Clone, PartialEq,FromRepr, AsRefStr, EnumIter)]
#[repr(u8)]
pub enum GapsDataSource {
  /// default/unknown (usually fallback for issues)
  Unknown          =  0u8,
  /// In-flight general computer 
  GCU              = 10u8,
  /// In-flight tracker computer 
  AUXGCU           = 20u8,
  /// In-flight tof computer 
  TOFCPU           = 30u8,
  /// Data sent over starlink (in general all telemetry, but we only used 
  /// starlink) 
  TELEMETRY        = 40u8,
}

expand_and_test_enum!(GapsDataSource, test_gapsdatasource_repr);

//---------------------------------------------------

/// The Caraspace object type determines the 
/// kind of object we are able to put in 
/// a frame and ultimate (de)serialize
#[cfg_attr(feature = "pybindings", pyclass(eq, eq_int))]
#[derive(Debug, Copy, Clone, PartialEq,FromRepr, AsRefStr, EnumIter)]
#[repr(u8)]
pub enum CRFrameType {
  /// default/unknown (usually fallback for issues)
  Unknown          =  0u8,
  /// Information about the current run 
  RunInfo          = 10u8,
  /// special representation of .gdml geometry 
  Geometry         = 20u8,
  /// calibration data - either tracker, tof or both
  Calibration      = 30u8,
  /// Status - special information about detector status 
  DetectorStatus   = 40u8,
  /// monitoring data, this frame does not contain any 
  /// physics events/packets 
  Monitoring       = 50u8,
  /// regular (good physics data) 
  Physics          = 100u8,
}

expand_and_test_enum!(CRFrameType, test_crframetype_repr);

//---------------------------------------------------

/// The name under which the CRFrameHeader is stored 
/// in a frame
pub const CRFRAMEHEADER_NAME : &str = "header";

//---------------------------------------------------

/// A specific type of CRFrameObject, which holds 
/// meta information concerning what this frame containes 
#[derive(Debug, Clone, PartialEq)]
#[cfg_attr(feature="pybindings", pyclass)] 
pub struct CRFrameHeader { 
  /// The version of this frame, needs to be compatible with 
  /// CRReader/Writer 
  pub version      : u8,
  /// Does this frame contain (physics/calibration) event data?
  pub is_event     : bool,
  /// Run id (if applicable) 
  pub run_id       : u16,
  /// Event id (if applicable) 
  pub event_id     : u32, 
  /// Frame id - that is a number which is increasing per each frame 
  /// by design, no frame id shall be missing. If it is, something 
  /// might actually be wrong 
  pub frame_id     : u32,
  /// What kind of data is stored in this frame? 
  /// - see CRFrameType reference 
  pub frame_type   : CRFrameType, 
  /// What data sources does this frame contain? 
  pub data_sources : Vec<GapsDataSource> 
}

impl CRFrameHeader {
  pub fn new() -> Self {
    Self {
      version      : 0,
      is_event     : false,
      run_id       : 0,
      event_id     : 0,
      frame_id     : 0,
      frame_type   : CRFrameType::Unknown,
      data_sources : Vec::<GapsDataSource>::new(),
    }
  }

  /// Append a data source to the data sources of this frame.
  ///
  /// Each data source can only be present once. If the 
  /// source is already present, a warning is issued and 
  /// it is not added again.
  pub fn add_datasource(&mut self, source : GapsDataSource) {
    if self.data_sources.contains(&source) {
      warn!("Data source {} is already present in this frame, not adding it again!", source);
      return;
    }
    self.data_sources.push(source);
  }
}

impl CRFrame {

  /// The CRFrameHeader of this frame, if it has one 
  /// (stored under CRFRAMEHEADER_NAME)
  pub fn get_header(&self) -> Option<CRFrameHeader> {
    if !self.has(CRFRAMEHEADER_NAME) {
      return None;
    }
    match self.get::<CRFrameHeader>(CRFRAMEHEADER_NAME) {
      Ok(header) => Some(header),
      Err(err)   => {
        error!("Unable to decode the CRFrameHeader of this frame! {err}");
        None
      }
    }
  }

  /// An empty frame only contains a CRFrameHeader. It 
  /// stands for an event which is missing in the data
  pub fn is_empty_event(&self) -> bool {
    self.index.len() == 1 && self.has(CRFRAMEHEADER_NAME)
  }
}

#[cfg(feature="pybindings")]
#[pymethods]
impl CRFrame {

  /// Add a CRFrameHeader to this frame (stored under "header")
  #[pyo3(name="put_header")]
  fn put_header_py(&mut self, header : CRFrameHeader) {
    self.put(header, CRFRAMEHEADER_NAME);
  }

  /// The CRFrameHeader of this frame, None if it does not have one
  #[getter]
  #[pyo3(name="header")]
  fn get_header_py(&self) -> Option<CRFrameHeader> {
    self.get_header()
  }

  /// True if this frame only contains a CRFrameHeader 
  /// (an event which is missing in the data)
  #[getter]
  #[pyo3(name="is_empty_event")]
  fn is_empty_event_py(&self) -> bool {
    self.is_empty_event()
  }

  /// The GPS time of this frame. It is not stored in 
  /// the frame itself, but used by the CRWriter for 
  /// the file summary
  #[getter]
  fn get_gpstime(&self) -> Option<f64> {
    self.gpstime
  }

  #[setter]
  fn set_gpstime(&mut self, gpstime : Option<f64>) {
    self.gpstime = gpstime;
  }
}

impl Default for CRFrameHeader {
  fn default() -> Self {
    Self::new()
  }
}

impl fmt::Display for CRFrameHeader {
  fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
    let mut repr = format!("<CRFrameHeader (version:{}) [{}]:", self.version, self.frame_type);
    repr += &(format!("\n  Frame id: {}", self.frame_id));
    if self.is_event {
      repr += &(format!("\n  Run/Event id: {}/{}", self.run_id, self.event_id)); 
    }
    if self.data_sources.len() > 0 { 
      repr += "\n data source : [";
    }
    for k in &self.data_sources {
      repr += &(format!(" {} ", k));
    }
    if self.data_sources.len() > 0 { 
      repr += "]";
    }
    repr += ">";
    write!(f, "{}", repr)
  }
}


//---------------------------------------------------

impl Serialization for CRFrameHeader {
  
  /// Decode a CRFrameHeader from a bytestream
  ///
  /// Layout (little endian): 
  ///   HEAD (2) | version (1) | is_event (1) | run_id (2) | event_id (4) |
  ///   frame_id (4) | frame_type (1) | n_sources (1) | sources (n_sources) | TAIL (2)
  fn from_bytestream(stream : &Vec<u8>,
                     pos    : &mut usize)
    -> Result<Self, SerializationError> {
    // fixed part of the header, including HEAD and TAIL
    // (= size of a header without any data sources)
    if stream.len() < *pos + 18 {
      return Err(SerializationError::StreamTooShort);
    }
    let head = parse_u16(stream, pos);
    if head != Self::HEAD {
      error!("Got wrong head bytes! Found {} instead of {}", head, Self::HEAD);
      return Err(SerializationError::HeadInvalid);
    }
    let mut header      = Self::new();
    header.version      = parse_u8  (stream, pos);
    header.is_event     = parse_bool(stream, pos);
    header.run_id       = parse_u16 (stream, pos);
    header.event_id     = parse_u32 (stream, pos);
    header.frame_id     = parse_u32 (stream, pos);
    header.frame_type   = CRFrameType::from(parse_u8(stream, pos));
    let n_sources       = parse_u8  (stream, pos) as usize;
    if stream.len() < *pos + n_sources + 2 {
      return Err(SerializationError::StreamTooShort);
    }
    for _ in 0..n_sources {
      header.data_sources.push(GapsDataSource::from(parse_u8(stream, pos)));
    }
    let tail = parse_u16(stream, pos);
    if tail != Self::TAIL {
      error!("Got wrong tail bytes! Found {} instead of {}", tail, Self::TAIL);
      return Err(SerializationError::TailInvalid);
    }
    Ok(header)
  }
  
  /// Encode a CRFrameHeader to a bytestream 
  fn to_bytestream(&self) -> Vec<u8> {
    let mut stream = Vec::<u8>::with_capacity(18 + self.data_sources.len());
    stream.extend_from_slice(&Self::HEAD.to_le_bytes());
    stream.push(self.version);
    stream.push(self.is_event as u8);
    stream.extend_from_slice(&self.run_id.to_le_bytes());
    stream.extend_from_slice(&self.event_id.to_le_bytes());
    stream.extend_from_slice(&self.frame_id.to_le_bytes());
    stream.push(self.frame_type as u8);
    // the number of sources is stored as u8 - there are only 
    // a handful of GapsDataSources, so this is plenty
    if self.data_sources.len() > u8::MAX as usize {
      error!("Too many data sources ({}), only the first {} will be serialized!", self.data_sources.len(), u8::MAX);
    }
    let n_sources = self.data_sources.len().min(u8::MAX as usize);
    stream.push(n_sources as u8);
    for k in &self.data_sources[0..n_sources] {
      stream.push(*k as u8);
    }
    stream.extend_from_slice(&Self::TAIL.to_le_bytes());
    stream
  }
}

impl Frameable for CRFrameHeader {
  const CRFRAMEOBJECT_TYPE : CRFrameObjectType = CRFrameObjectType::CRFrameHeader;
}

//---------------------------------------------------

#[cfg(feature="pybindings")]
#[pymethods]
impl CRFrameHeader {

  /// The version of this frame
  #[getter]
  fn get_version(&self) -> u8 {
    self.version
  }

  #[setter]
  fn set_version(&mut self, version : u8) {
    self.version = version;
  }

  /// Does this frame contain (physics/calibration) event data?
  #[getter]
  fn get_is_event(&self) -> bool {
    self.is_event
  }

  #[setter]
  fn set_is_event(&mut self, is_event : bool) {
    self.is_event = is_event;
  }

  /// Run id (if applicable)
  #[getter]
  fn get_run_id(&self) -> u16 {
    self.run_id
  }

  #[setter]
  fn set_run_id(&mut self, run_id : u16) {
    self.run_id = run_id;
  }

  /// Event id (if applicable)
  #[getter]
  fn get_event_id(&self) -> u32 {
    self.event_id
  }

  #[setter]
  fn set_event_id(&mut self, event_id : u32) {
    self.event_id = event_id;
  }

  /// Frame id - increasing per frame, no frame id shall be missing
  #[getter]
  fn get_frame_id(&self) -> u32 {
    self.frame_id
  }

  #[setter]
  fn set_frame_id(&mut self, frame_id : u32) {
    self.frame_id = frame_id;
  }

  /// What kind of data is stored in this frame?
  #[getter]
  fn get_frame_type(&self) -> CRFrameType {
    self.frame_type
  }

  #[setter]
  fn set_frame_type(&mut self, frame_type : CRFrameType) {
    self.frame_type = frame_type;
  }

  /// What data sources does this frame contain? (read-only)
  ///
  /// Note: this returns a copy, appending to the returned 
  /// list does not change the header. Use add_datasource instead.
  #[getter]
  fn get_data_sources(&self) -> Vec<GapsDataSource> {
    self.data_sources.clone()
  }

  /// Append a data source to the data sources of this frame.
  /// If the source is already present, a warning is issued 
  /// and it is not added again.
  #[pyo3(name="add_datasource")]
  fn add_datasource_py(&mut self, source : GapsDataSource) {
    self.add_datasource(source);
  }

  #[cfg(feature="random")]
  #[staticmethod]
  #[pyo3(name="from_random")]
  fn from_random_py() -> Self {
    Self::from_random()
  }
}

#[cfg(feature="pybindings")]
pythonize!(CRFrameHeader);

//---------------------------------------------------

#[cfg(feature="random")]
impl FromRandom for CRFrameHeader {

  fn from_random() -> Self {
    let mut h      = Self::new();
    let mut rng    = rand::rng();
    h.version      = rng.random::<u8>();
    h.is_event     = rng.random::<bool>();
    h.run_id       = rng.random::<u16>();
    h.event_id     = rng.random::<u32>();
    h.frame_id     = rng.random::<u32>();
    h.frame_type   = CRFrameType::from_random();
    // a random subset of the data sources, without duplicates
    for source in GapsDataSource::iter() {
      if rng.random::<bool>() {
        h.add_datasource(source);
      }
    }
    h
  }
}

//---------------------------------------------------

#[cfg(test)]
mod tests {
  use super::*;
  
  #[test]
  #[cfg(feature="random")]
  fn serialize_deserialize_crframeheader() {
    for _ in 0..100 {
      let h       = CRFrameHeader::from_random();
      let stream  = h.to_bytestream();
      assert_eq!(stream.len(), 18 + h.data_sources.len());
      let mut pos = 0;
      let test    = CRFrameHeader::from_bytestream(&stream, &mut pos).unwrap();
      assert_eq!(h, test);
      assert_eq!(pos, stream.len());
    }
  }
  
  #[test]
  fn crframeheader_add_datasource_no_duplicates() {
    let mut h = CRFrameHeader::new();
    h.add_datasource(GapsDataSource::TOFCPU);
    h.add_datasource(GapsDataSource::GCU);
    h.add_datasource(GapsDataSource::TOFCPU);
    assert_eq!(h.data_sources, vec![GapsDataSource::TOFCPU, GapsDataSource::GCU]);
  }
  
  #[test]
  #[cfg(feature="random")]
  fn pack_crframeheader() {
    for _ in 0..100 {
      let h    = CRFrameHeader::from_random();
      let test : CRFrameHeader = h.pack().extract().unwrap();
      assert_eq!(h, test);
    }
  }
  
  #[test]
  #[cfg(feature="random")]
  fn crframeheader_stream_too_short() {
    let h      = CRFrameHeader::from_random();
    let stream = h.to_bytestream();
    for k in 0..stream.len() {
      let short = stream[0..k].to_vec();
      assert!(CRFrameHeader::from_bytestream(&short, &mut 0).is_err());
    }
  }
}
