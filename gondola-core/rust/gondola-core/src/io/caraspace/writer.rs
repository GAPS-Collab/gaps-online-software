// This file is part of gaps-online-software and published 
// under the GPLv3 license

use crate::prelude::*;

/// Write CRFrames ("caraspace frames") to disk. 
/// 
/// A frame can hold any TOF/TelemetryPacket.
/// Data are written to disk in sequential matter,
/// where frames can be added one at a time and 
/// buffered for efficient writing
///
/// -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
///
/// How to create a new CRWriter (python)
///
/// # Arguments
///
/// * file_path        (str) : Path to store the file under
/// * run_id           (u32) : Run ID for this file (will be written in filename)
/// * subrun_id        (u32) : Sub-Run ID for this file (will be written in filename. 
///                            If None, a generic "0" will be used
/// * timestamp        (str) : The writer will add an automatic timestamp to the current file
///                            based on the current time. This option allows to overwrite 
///                            that behaviour
/// * file_len_gcu_sec (u32) : If not None, this will use the gcu time from added packets 
///                            as the timestamp in the filename, and will write a new file 
///                            every given number of seconds
#[cfg_attr(feature="pybindings", pyclass)]
pub struct CRWriter {

  /// The file we are currently writing to. None after a 
  /// file has been closed, the next file is only opened 
  /// when the next frame arrives (so there are no empty files)
  pub file            : Option<File>,
  /// location to store the file
  pub file_path       : String,
  /// The maximum number of packets 
  /// for a single file. Ater this 
  /// number is reached, a new 
  /// file is started.
  pub pkts_per_file   : usize,
  /// The maximum number of (Mega)bytes
  /// per file. After this a new file 
  /// is started
  pub mbytes_per_file     : usize,
  /// the name of the current file we are writing to
  pub file_name           : String,
  pub run_id              : u32,
  file_id                 : usize,
  /// internal packet counter, number of 
  /// packets which went through the writer
  n_packets               : usize,
  /// internal counter for bytes written in 
  /// this file
  file_nbytes_wr          : usize,
  /// it can also take a timestamp, in case we 
  /// don't want to use the current time when the 
  /// file is written
  pub file_timestamp      : Option<String>,
  /// if writing a new file every gcu seconds, keep 
  /// the first gcutimestamp 
  pub first_gcu_timestamp : Option<u64>,
  /// Write a new file every gcu seconds (from telemetry packet header) 
  pub file_len_gcu_sec    : Option<u32>,
  /// only complain once about frames without timestamp 
  /// when writing files every gcu seconds
  warned_no_timestamp     : bool,
  /// The summary of the current file, which will be 
  /// written as the footer when the file is closed
  summary                 : CRFileSummary,
  /// number of frames in the current file with a CRFrameHeader
  n_frames_with_header    : u32,
  /// frames in the current file with data, but no data 
  /// sources in their header
  n_data_without_source   : u32,
  /// frames in the current file with only a header, but 
  /// data sources in it
  n_empty_with_source     : u32,
}

impl CRWriter {

  /// Instantiate a new PacketWriter 
  ///
  /// # Arguments
  ///
  /// * file_path        : Path to store the file under
  /// * run_id           : Run ID for this file (will be written in filename)
  /// * subrun_id        : Sub-Run ID for this file (will be written in filename. 
  ///                      If None, a generic "0" will be used
  /// * timestamp        : The writer will add an automatic timestamp to the current file
  ///                      based on the current time. This option allows to overwrite 
  ///                      that behaviour
  /// * file_len_gcu_sec : If not None, this will use the gcu time from added packets 
  ///                      as the timestamp in the filename, and will write a new file 
  ///                      every given number of seconds
  pub fn new(mut file_path : String, run_id : u32,
             subrun_id : Option<u64>, timestamp : Option<String>, file_len_gcu_sec : Option<u32>, delete_if_exist : bool) -> Self {
    if file_len_gcu_sec.is_some() {
      if timestamp.is_none() {
        panic!("If the writer should operate in the mode where it writes a new file every x seconds depending on the delta of gcu times in the packets, it needs the first timestamp given. This needs to be the first timestamp of the packets to be written");
      }
    }
    if !file_path.ends_with("/") {
      file_path += "/";
    }
    // check if this path exists 
    let tmppath = Path::new(&file_path);
    if !tmppath.exists() {
      fs::create_dir_all(tmppath)
      .expect(&format!("Failed to create directory at: {}", file_path));
    }

    let first_timestamp = timestamp.clone();
    let subrun          = subrun_id.unwrap_or(0);
    let filename        = format!("{}{}", file_path, get_runfilename(run_id, subrun, None, timestamp, false));
    let path     = Path::new(&filename); 
    //println!("Writing to file {filename}");
    //FIXME - do we really want to have this append here?
    if path.exists() && delete_if_exist {
      fs::remove_file(path).expect(&format!("Tried to delete {}, but that failed!", filename));
    }
    let file = Self::open_file(path);
    //file_name = filename;
    let mut first_gcu_timestamp = None;
    if first_timestamp.is_some() {
      first_gcu_timestamp = get_unix_timestamp(&first_timestamp.unwrap(), None);
    }
    let mut summary = CRFileSummary::new();
    summary.run_id  = run_id;
    summary.subrun  = subrun;
    Self {
      file                : Some(file),
      file_path           : file_path,
      pkts_per_file       : 0,
      mbytes_per_file     : 420,
      run_id              : run_id,
      file_nbytes_wr      : 0,    
      // the subrun id for the next file 
      file_id             : subrun as usize + 1,
      n_packets           : 0,
      file_name           : filename,
      file_timestamp      : None,
      first_gcu_timestamp : first_gcu_timestamp,
      file_len_gcu_sec    : file_len_gcu_sec,
      warned_no_timestamp : false,
      summary             : summary,
      n_frames_with_header : 0,
      n_data_without_source : 0,
      n_empty_with_source   : 0,
    }
  }

  /// Open a file for appending. 
  fn open_file(path : &Path) -> File {
    if let Ok(meta) = fs::metadata(path) {
      if meta.len() > 0 {
        warn!("File {} exists already and is not empty! Will append to it, its footer will then be in the middle of the file!", path.display());
      }
    }
    OpenOptions::new().create(true).append(true).open(path).expect(&format!("Unable to open file {}", path.display()))
  }

  /// Update the summary of the current file with a frame
  fn add_to_summary(&mut self, frame : &CRFrame) {
    self.summary.n_frames += 1;
    if let Some(ts) = frame.timestamp {
      if self.summary.first_gcutime == 0.0 {
        self.summary.first_gcutime = ts;
      }
      self.summary.last_gcutime = ts;
    }
    if let Some(ts) = frame.gpstime {
      if self.summary.first_gpstime == 0.0 {
        self.summary.first_gpstime = ts;
      }
      self.summary.last_gpstime = ts;
    }
    let header = match frame.get_header() {
      None    => return,
      Some(h) => h
    };
    let evid = header.event_id;
    if self.n_frames_with_header == 0 {
      self.summary.min_evid = evid;
      self.summary.max_evid = evid;
    } else {
      self.summary.min_evid = self.summary.min_evid.min(evid);
      self.summary.max_evid = self.summary.max_evid.max(evid);
    }
    self.n_frames_with_header += 1;
    for source in &header.data_sources {
      if !self.summary.data_sources.contains(source) {
        self.summary.data_sources.push(*source);
      }
    }
    // the header has to agree with the content of the frame. 
    // This is only reported, the frame is written as it is
    if !frame.is_empty_event() && header.data_sources.is_empty() {
      if self.n_data_without_source == 0 {
        error!("Frame for event {} contains data, but its header has no data sources! Use CRFrame::add_datasource when adding packets", evid);
      }
      self.n_data_without_source += 1;
    }
    if frame.is_empty_event() && !header.data_sources.is_empty() {
      if self.n_empty_with_source == 0 {
        error!("Frame for event {} contains only its header, but the header has data sources {:?}!", evid, header.data_sources);
      }
      self.n_empty_with_source += 1;
    }
    if frame.is_empty_event() {
      // consecutive empty frames form one gap
      match self.summary.missing_evid.last_mut() {
        Some(gap) if gap.0 as u64 + gap.1 as u64 == evid as u64 => {
          gap.1 += 1;
        }
        _ => {
          self.summary.missing_evid.push((evid, 1));
        }
      }
    }
  }

  /// Finish the current file: write the footer with the 
  /// summary of the file and sync it to disk. 
  ///
  /// If more frames are added after that, they go to a new 
  /// file. Closing an already closed writer does nothing. 
  /// Files without frames do not get a footer.
  pub fn close(&mut self) {
    let mut file = match self.file.take() {
      None    => return,
      Some(f) => f
    };
    if self.summary.n_frames > 0 {
      if self.n_frames_with_header == 0 {
        info!("None of the frames in {} has a CRFrameHeader, the footer will not have any event ids!", self.file_name);
      }
      if self.n_data_without_source > 0 {
        error!("{} frames in {} contain data, but no data sources in their header. The data sources in the footer are incomplete!", self.n_data_without_source, self.file_name);
      }
      if self.n_empty_with_source > 0 {
        error!("{} frames in {} contain only a header, but with data sources!", self.n_empty_with_source, self.file_name);
      }
      let footer = self.summary.to_footer();
      match file.write_all(footer.as_slice()) {
        Err(err) => error!("Writing the footer to {} failed! {}", self.file_name, err),
        Ok(_)    => ()
      }
    }
    match file.sync_all() {
      Err(err) => error!("Unable to sync file {} to disc! {err}", self.file_name),
      Ok(_)    => ()
    }
    self.n_packets            = 0;
    self.file_nbytes_wr       = 0;
    self.n_frames_with_header = 0;
    self.n_data_without_source = 0;
    self.n_empty_with_source   = 0;
    self.summary              = CRFileSummary::new();
    self.summary.run_id       = self.run_id;
  }

  /// The full path of the next file
  fn get_filename(&self, timestamp : Option<String>) -> String {
    format!("{}{}", self.file_path, get_runfilename(self.run_id, self.file_id as u64, None, timestamp, false))
  }

  pub fn get_file(&self, timestamp : Option<String>) -> File { 
    let filename = self.get_filename(timestamp);
    //let filename = self.file_path.clone() + &get_runfilename(runid,self.file_id as u64, None);
    let path     = Path::new(&filename); 
    info!("Writing to file {filename}");
    Self::open_file(path)
  }

  /// Induce serialization to disk for a CRFrame
  ///
  ///
  pub fn add_frame(&mut self, frame : &CRFrame) {
    if self.file.is_none() {
      // the previous file has been closed, start the next one
      self.file_name      = self.get_filename(self.file_timestamp.clone());
      self.file           = Some(self.get_file(self.file_timestamp.clone()));
      self.summary.subrun = self.file_id as u64;
      self.file_id       += 1;
    }
    let buffer = frame.to_bytestream();
    self.file_nbytes_wr += buffer.len();
    if let Some(file) = self.file.as_mut() {
      match file.write_all(buffer.as_slice()) {
        Err(err) => error!("Writing to file to path {} failed! {}", self.file_path, err),
        Ok(_)    => ()
      }
    }
    self.add_to_summary(frame);
    self.n_packets += 1;
    let mut newfile = false;
    if self.pkts_per_file != 0 {
      if self.n_packets == self.pkts_per_file {
        newfile = true;
      }
    } else if let Some(file_len) = self.file_len_gcu_sec {
      // a file length in gcu time was explicitly requested, 
      // so it takes precedence over the file size
      match (frame.timestamp, self.first_gcu_timestamp) {
        (Some(ts), Some(first_ts)) => {
          if ts - first_ts as f64 > file_len as f64 {
            newfile = true; 
            self.file_timestamp      = get_utc_timestamp_from_unix(ts); 
            self.first_gcu_timestamp = Some(ts as u64);
          }
        }
        _ => {
          if !self.warned_no_timestamp {
            error!("Can not start a new file every {} gcu seconds, since the frame (or the writer) does not have a timestamp! Use record_timestamp when adding packets to the frame. Writing everything to {}", file_len, self.file_name);
            self.warned_no_timestamp = true;
          }
        }
      }
    } else if self.mbytes_per_file != 0 {
      // multiply by mebibyte
      if self.file_nbytes_wr >= self.mbytes_per_file * 1_048_576 {
        newfile = true;
      }
    }
    if newfile {
      // the next file will be opened with the next frame
      self.close();
    }
  debug!("CRFrame written!");
  }
}

impl Drop for CRWriter {
  /// Make sure the footer gets written when the 
  /// writer goes out of scope (also from python)
  fn drop(&mut self) {
    self.close();
  }
}

// deliberately no Default: there is no sensible default 
// location to write files to (an empty path would write 
// into the root directory "/")

impl fmt::Display for CRWriter {
  fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
    let mut repr = String::from("<CRWriter:");
    repr += &(format!("\n  path: {}", self.file_path)); 
    repr += ">";
    write!(f, "{}", repr)
  }
}

#[cfg(feature="pybindings")]
#[pymethods]
impl CRWriter {
  
  #[new]
  #[pyo3(signature = (filename, run_id, subrun_id = None, timestamp = None, file_len_gcu_sec = None, delete_if_exist = false))]
  fn new_py(filename : String, run_id : u32, subrun_id : Option<u64>, timestamp : Option<String>, file_len_gcu_sec : Option<u32>, delete_if_exist : bool) -> Self {
    Self::new(filename, run_id, subrun_id, timestamp, file_len_gcu_sec, delete_if_exist)
  }

  #[getter] 
  #[pyo3(name="current_filename")] 
  fn get_current_filename_py(&self) -> String { 
    self.file_name.clone()
  }

  fn set_mbytes_per_file(&mut self, fsize : usize) {
    self.mbytes_per_file = fsize;
  }

  fn set_file_timestamp(&mut self, timestamp : String) {
    self.file_timestamp = Some(timestamp);
  }
  
  #[pyo3(name="add_frame")]
  fn add_frame_py(&mut self, frame : CRFrame) {
    self.add_frame(&frame);  
  }

  /// Finish the current file and write its footer. 
  /// Frames added afterwards go to a new file.
  #[pyo3(name="close")]
  fn close_py(&mut self) {
    self.close();
  }

  fn __enter__(slf : PyRef<'_, Self>) -> PyRef<'_, Self> {
    slf
  }

  #[pyo3(signature = (_exc_type=None, _exc_value=None, _traceback=None))]
  fn __exit__(&mut self, _exc_type : Option<Py<PyAny>>, _exc_value : Option<Py<PyAny>>, _traceback : Option<Py<PyAny>>) -> bool {
    self.close();
    false
  }
}

#[cfg(feature="pybindings")]
pythonize_display!(CRWriter);


//---------------------------------------------------

#[cfg(test)]
mod tests {
  use super::*;

  /// The names of all files in a directory, sorted
  fn files_in(dir : &Path) -> Vec<String> {
    let mut names : Vec<String> = fs::read_dir(dir).unwrap()
      .map(|f| f.unwrap().file_name().into_string().unwrap())
      .collect();
    names.sort();
    names
  }

  fn frame_at(ts : Option<f64>) -> CRFrame {
    let mut frame   = CRFrame::new();
    frame.timestamp = ts;
    frame
  }

  #[test]
  fn crwriter_new_file_every_gcu_seconds() {
    // the default file size must not prevent writing 
    // a new file every file_len_gcu_sec seconds
    let dir    = tempfile::tempdir().unwrap();
    let t0     = 1_700_000_000.0;
    let ts     = get_utc_timestamp_from_unix(t0);
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, ts.clone(), Some(60), false);
    assert_ne!(wr.mbytes_per_file, 0);
    for dt in [0.0, 30.0, 59.0, 61.0, 90.0, 122.0] {
      wr.add_frame(&frame_at(Some(t0 + dt)));
    }
    // 0-61 s and 90-122 s. The frame at 122 s closes the second 
    // file, but no (empty) third file is opened
    let files = files_in(dir.path());
    assert_eq!(files.len(), 2, "{:?}", files);
    assert!(files.contains(&format!("Run42_0.{}.gaps", ts.unwrap())));
    // the writer knows about the file it has last written to 
    assert_eq!(wr.file_name, format!("{}/Run42_1.{}.gaps", dir.path().display(), get_utc_timestamp_from_unix(t0 + 61.0).unwrap()));
  }

  #[test]
  fn crwriter_gcu_seconds_without_timestamp() {
    // frames without timestamp must not crash the writer, 
    // everything goes into the first file
    let dir    = tempfile::tempdir().unwrap();
    let ts     = get_utc_timestamp_from_unix(1_700_000_000.0);
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, ts, Some(60), false);
    for _ in 0..5 {
      wr.add_frame(&frame_at(None));
    }
    assert_eq!(files_in(dir.path()).len(), 1);
  }

  #[test]
  fn crwriter_subrun_numbering() {
    // the files continue counting from the given subrun id
    let dir    = tempfile::tempdir().unwrap();
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, Some(5), Some(String::from("231114_221320")), None, false);
    wr.pkts_per_file = 2;
    let mut fnames = vec![wr.file_name.clone()];
    for _ in 0..6 {
      wr.add_frame(&frame_at(None));
      if *fnames.last().unwrap() != wr.file_name {
        fnames.push(wr.file_name.clone());
      }
    }
    let subruns : Vec<String> = fnames.iter()
      .map(|f| Path::new(f).file_name().unwrap().to_str().unwrap().split('.').next().unwrap().to_string())
      .collect();
    // no empty file Run42_8 after the last frame
    assert_eq!(subruns, vec!["Run42_5", "Run42_6", "Run42_7"]);
    assert_eq!(files_in(dir.path()).len(), 3);
    // the current file name always points to a file which exists
    for f in &fnames {
      assert!(Path::new(f).exists(), "{}", f);
    }
  }

  /// Read the summary from the footer of a file
  fn read_summary(fname : &str) -> Option<CRFileSummary> {
    let bytes = fs::read(fname).unwrap();
    let len   = CRFileSummary::footer_len_from_trailer(&bytes)? as usize;
    let frame = CRFrame::from_bytestream(&bytes, &mut (bytes.len() - len)).unwrap();
    Some(frame.get::<CRFileSummary>(CRFILESUMMARY_NAME).unwrap())
  }

  /// A frame with a header and some data, or an empty 
  /// frame for a missing event
  fn event_frame(evid : u32, sources : &[GapsDataSource], gcutime : f64) -> CRFrame {
    let mut frame  = CRFrame::new();
    let mut header = CRFrameHeader::new();
    header.event_id = evid;
    for k in sources {
      header.add_datasource(*k);
    }
    frame.put(header, CRFRAMEHEADER_NAME);
    if !sources.is_empty() {
      frame.put(TofPacket::new(), "TofPacket");
      frame.timestamp = Some(gcutime);
      frame.gpstime   = Some(gcutime + 18.0);
    }
    frame
  }

  #[test]
  fn crwriter_footer() {
    let dir    = tempfile::tempdir().unwrap();
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, Some(3), Some(String::from("231114_221320")), None, false);
    let fname  = wr.file_name.clone();
    for evid in 10..20u32 {
      let frame = match evid {
        // a cluster of missing events
        12 | 13 | 14 => event_frame(evid, &[], 0.0),
        // and a single one
        17           => event_frame(evid, &[], 0.0),
        _            => event_frame(evid, &[GapsDataSource::TOFCPU, GapsDataSource::GCU], 1000.0 + evid as f64),
      };
      wr.add_frame(&frame);
    }
    // nothing is written before the file is closed
    assert_eq!(read_summary(&fname), None);
    wr.close();
    let s = read_summary(&fname).unwrap();
    assert_eq!((s.run_id, s.subrun, s.n_frames), (42, 3, 10));
    assert_eq!((s.min_evid, s.max_evid), (10, 19));
    assert_eq!(s.missing_evid, vec![(12, 3), (17, 1)]);
    assert_eq!(s.data_sources, vec![GapsDataSource::TOFCPU, GapsDataSource::GCU]);
    assert_eq!((s.first_gcutime, s.last_gcutime), (1010.0, 1019.0));
    assert_eq!((s.first_gpstime, s.last_gpstime), (1028.0, 1037.0));
    // closing again does not write a second footer
    let size = fs::metadata(&fname).unwrap().len();
    wr.close();
    assert_eq!(fs::metadata(&fname).unwrap().len(), size);
    // a new frame goes into the next file with its own footer
    wr.add_frame(&event_frame(20, &[GapsDataSource::AUXGCU], 2000.0));
    assert!(wr.file_name.contains("Run42_4."));
    let next = wr.file_name.clone();
    drop(wr);
    let s = read_summary(&next).unwrap();
    assert_eq!((s.subrun, s.n_frames, s.min_evid, s.max_evid), (4, 1, 20, 20));
    assert!(s.missing_evid.is_empty());
  }

  #[test]
  fn crwriter_footer_on_drop_and_rotation() {
    let dir    = tempfile::tempdir().unwrap();
    {
      let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, Some(String::from("231114_221320")), None, false);
      wr.pkts_per_file = 3;
      for evid in 0..7u32 {
        wr.add_frame(&event_frame(evid, &[GapsDataSource::TOFCPU], 1.0));
      }
      // the writer goes out of scope here
    }
    let files = files_in(dir.path());
    assert_eq!(files.len(), 3, "{:?}", files);
    let mut ranges = Vec::<(u64, u32, u32, u32)>::new();
    for f in &files {
      let s = read_summary(&format!("{}/{}", dir.path().display(), f)).unwrap();
      ranges.push((s.subrun, s.n_frames, s.min_evid, s.max_evid));
    }
    ranges.sort();
    assert_eq!(ranges, vec![(0, 3, 0, 2), (1, 3, 3, 5), (2, 1, 6, 6)]);
  }

  #[test]
  fn crwriter_no_footer_without_frames() {
    // the first file is created right away, it 
    // stays empty if no frames are written
    let dir    = tempfile::tempdir().unwrap();
    let wr     = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, Some(String::from("231114_221320")), None, false);
    let fname  = wr.file_name.clone();
    drop(wr);
    assert_eq!(fs::metadata(&fname).unwrap().len(), 0);
  }

  #[test]
  fn crwriter_frames_without_header() {
    // frames without CRFrameHeader are counted, but 
    // do not give event ids
    let dir    = tempfile::tempdir().unwrap();
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, Some(String::from("231114_221320")), None, false);
    let fname  = wr.file_name.clone();
    for _ in 0..4 {
      wr.add_frame(&frame_at(Some(5.0)));
    }
    drop(wr);
    let s = read_summary(&fname).unwrap();
    assert_eq!((s.n_frames, s.min_evid, s.max_evid), (4, 0, 0));
    assert_eq!((s.first_gcutime, s.last_gcutime), (5.0, 5.0));
    assert!(s.data_sources.is_empty() && s.missing_evid.is_empty());
  }

  #[test]
  fn crwriter_filled_empty_frame() {
    // a frame which was empty (missing event) and got its 
    // data later on is not missing anymore
    let dir    = tempfile::tempdir().unwrap();
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, Some(String::from("231114_221320")), None, false);
    let fname  = wr.file_name.clone();
    let mut filled = event_frame(11, &[], 0.0);
    filled.put(TofPacket::new(), "TofPacket");
    filled.add_datasource(GapsDataSource::AUXGCU).unwrap();
    wr.add_frame(&event_frame(10, &[GapsDataSource::TOFCPU], 1.0));
    wr.add_frame(&filled);
    wr.add_frame(&event_frame(12, &[], 0.0));
    assert_eq!((wr.n_data_without_source, wr.n_empty_with_source), (0, 0));
    drop(wr);
    let s = read_summary(&fname).unwrap();
    assert_eq!(s.missing_evid, vec![(12, 1)]);
    assert_eq!(s.data_sources, vec![GapsDataSource::TOFCPU, GapsDataSource::AUXGCU]);
  }

  #[test]
  fn crwriter_reports_inconsistent_headers() {
    let dir    = tempfile::tempdir().unwrap();
    let mut wr = CRWriter::new(dir.path().to_str().unwrap().to_string(), 42, None, Some(String::from("231114_221320")), None, false);
    let fname  = wr.file_name.clone();
    // data, but the data source was not added to the header
    let mut forgotten = event_frame(20, &[], 0.0);
    forgotten.put(TofPacket::new(), "TofPacket");
    wr.add_frame(&forgotten);
    wr.add_frame(&forgotten);
    // only a header, but with data sources
    let mut header  = CRFrameHeader::new();
    header.event_id = 21;
    header.add_datasource(GapsDataSource::GCU);
    let mut empty   = CRFrame::new();
    empty.put_header(header);
    wr.add_frame(&empty);
    assert_eq!((wr.n_data_without_source, wr.n_empty_with_source), (2, 1));
    // the frames are written as they are
    wr.close();
    assert_eq!((wr.n_data_without_source, wr.n_empty_with_source), (0, 0));
    let s = read_summary(&fname).unwrap();
    assert_eq!(s.n_frames, 3);
    assert_eq!(s.missing_evid, vec![(21, 1)]);
    assert_eq!(s.data_sources, vec![GapsDataSource::GCU]);
  }
}
