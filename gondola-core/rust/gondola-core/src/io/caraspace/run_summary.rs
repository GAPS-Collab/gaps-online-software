//! Caraspace I/O system - the summary of a whole run
//!
// The following file is part of gaps-online-software and published
// under the GPLv3 license

use crate::prelude::*;

//---------------------------------------------------

/// Old python RunMeta files of runs without events have
/// `start_event_id = inf`. A non-finite float means "not set"
/// and becomes 0, every other non-integer is an error.
fn evid_or_unset<'de, D>(deserializer : D) -> Result<u32, D::Error>
  where D: serde::Deserializer<'de> {
  #[derive(serde::Deserialize)]
  #[serde(untagged)]
  enum IntOrFloat { Int(u32), Float(f64) }
  match <IntOrFloat as serde::Deserialize>::deserialize(deserializer)? {
    IntOrFloat::Int(v)                       => Ok(v),
    IntOrFloat::Float(v) if !v.is_finite()   => Ok(0),
    IntOrFloat::Float(v)                     => Err(serde::de::Error::custom(format!("event id {} is not an integer", v))),
  }
}

//---------------------------------------------------

/// Meta information about a whole run, combined from the
/// CRFileSummaries (footers) of its files.
///
/// This is the successor of the python `gondola.run.RunMeta`.
/// The first fields have the same names and meaning as in
/// RunMeta, so existing `run<id>.meta.toml` files can be
/// loaded, the remaining ones are new.
///
/// Event ids restart with every run, so a RunSummary is
/// only valid for a single run. Combining summaries of
/// different runs panics.
///
/// Three kinds of "missing" are distinguished:
///  * missing_evid : event ids with an empty frame (known gaps,
///                   e.g. filled in by a merge)
///  * uncovered    : event ids between the event id ranges of
///                   two files, which are in no file at all
///  * overlaps     : event ids which are in the range of more
///                   than one file (duplicates)
/// missing_evids is the total number of event ids in
/// [start_event_id, stop_event_id] without data, whatever
/// the reason (it is negative if there are duplicates).
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
#[serde(default)]
#[cfg_attr(feature="pybindings", pyclass(get_all))]
pub struct RunSummary {
  // --- fields of the python RunMeta ---
  /// GPS time of the first event (0 if there is none)
  pub start_gps_time       : f64,
  /// GPS time of the last event (0 if there is none)
  pub stop_gps_time        : f64,
  /// GCU time of the first event (0 if there is none)
  pub start_gcu_time       : f64,
  /// GCU time of the last event (0 if there is none)
  pub stop_gcu_time        : f64,
  pub run_id               : u32,
  /// Smallest event id of the run
  #[serde(deserialize_with = "evid_or_unset")]
  pub start_event_id       : u32,
  /// Largest event id of the run
  #[serde(deserialize_with = "evid_or_unset")]
  pub stop_event_id        : u32,
  /// Number of event ids in [start_event_id, stop_event_id]
  /// without data. Negative, if there are duplicates.
  pub missing_evids        : i64,
  /// Run time from GPS times, or GCU times if there are no GPS times
  pub runtime_h            : f64,
  /// Number of events with data (empty frames are not counted)
  pub n_events             : u64,
  /// n_events/runtime in Hz (0 if the runtime is 0)
  pub avg_rate             : f64,
  /// Number of track triggers in the run. Not in the
  /// CRFileSummary, so not filled by from_file_summaries
  pub n_track_trgs         : u64,
  /// Number of GAPS triggers in the run. Not in the
  /// CRFileSummary, so not filled by from_file_summaries
  pub n_gaps_trgs          : u64,
  // --- new fields ---
  /// The CRFileSummary version of all files
  pub version              : u8,
  /// Number of frames in all files, including empty frames
  pub n_frames             : u64,
  /// All data sources which appear in the run
  pub data_sources         : Vec<GapsDataSource>,
  /// Clusters of event ids with empty frames, sorted and
  /// merged across file boundaries: (first event id, number of ids)
  pub missing_evid         : Vec<(u32, u32)>,
  /// Event ids between the ranges of two consecutive
  /// files (in no file at all): (first event id, number of ids)
  pub uncovered            : Vec<(u32, u32)>,
  /// Event ids which are in the range of more than one
  /// file: (first event id, number of ids)
  pub overlaps             : Vec<(u32, u32)>,
  /// The subruns (file numbers) of all files with a footer, sorted
  pub subruns              : Vec<u64>,
  /// All files of the run
  pub files                : Vec<String>,
  /// The files without a footer. If there are any,
  /// the summary is incomplete.
  pub files_without_footer : Vec<String>,
}

impl RunSummary {

  pub fn new() -> Self {
    Self {
      start_gps_time       : 0.0,
      stop_gps_time        : 0.0,
      start_gcu_time       : 0.0,
      stop_gcu_time        : 0.0,
      run_id               : 0,
      start_event_id       : 0,
      stop_event_id        : 0,
      missing_evids        : 0,
      runtime_h            : 0.0,
      n_events             : 0,
      avg_rate             : 0.0,
      n_track_trgs         : 0,
      n_gaps_trgs          : 0,
      version              : 0,
      n_frames             : 0,
      data_sources         : Vec::<GapsDataSource>::new(),
      missing_evid         : Vec::<(u32, u32)>::new(),
      uncovered            : Vec::<(u32, u32)>::new(),
      overlaps             : Vec::<(u32, u32)>::new(),
      subruns              : Vec::<u64>::new(),
      files                : Vec::<String>::new(),
      files_without_footer : Vec::<String>::new(),
    }
  }

  /// Combine the summaries of the files of one run
  ///
  /// # Arguments:
  ///   * filenames : The files of the run, in any order
  ///   * summaries : The summary of each file, in the same order
  ///                 as filenames (None for files without footer)
  ///
  /// # Returns:
  ///   None if none of the files has a footer
  ///
  /// # Panics:
  ///   If the files belong to different runs or have different
  ///   summary versions, or if the two arguments differ in length
  pub fn from_file_summaries(filenames : &[String],
                             summaries : &[Option<CRFileSummary>]) -> Option<Self> {
    assert_eq!(filenames.len(), summaries.len(), "Need exactly one (optional) summary per file!");
    let mut rs = Self::new();
    rs.files   = filenames.to_vec();
    let mut parts = Vec::<&CRFileSummary>::new();
    for (fname, summary) in filenames.iter().zip(summaries) {
      match summary {
        None    => rs.files_without_footer.push(fname.clone()),
        Some(s) => parts.push(s),
      }
    }
    if parts.is_empty() {
      return None;
    }
    rs.run_id  = parts[0].run_id;
    rs.version = parts[0].version;
    for (fname, summary) in filenames.iter().zip(summaries) {
      if let Some(s) = summary {
        if s.run_id != rs.run_id {
          panic!("A RunSummary is only valid for a single run! {} is from run {}, but {} is from run {}",
                 fname, s.run_id, filenames[0], rs.run_id);
        }
        if s.version != rs.version {
          panic!("Can not combine CRFileSummary versions {} and {} ({})!", rs.version, s.version, fname);
        }
      }
    }
    // the order of the files does not matter
    parts.sort_by_key(|s| (s.min_evid, s.max_evid));
    rs.start_event_id = parts[0].min_evid;
    rs.stop_event_id  = parts.iter().map(|s| s.max_evid).max().unwrap();
    // ranges between and across the files
    let mut covered_to = parts[0].max_evid as u64;
    for s in &parts[1..] {
      let (min, max) = (s.min_evid as u64, s.max_evid as u64);
      if min > covered_to + 1 {
        rs.uncovered.push(((covered_to + 1) as u32, (min - covered_to - 1) as u32));
      } else if min <= covered_to {
        rs.overlaps.push((min as u32, (max.min(covered_to) - min + 1) as u32));
      }
      covered_to = covered_to.max(max);
    }
    // empty frames, merged across file boundaries
    let mut gaps : Vec<(u32, u32)> = parts.iter().flat_map(|s| s.missing_evid.iter().copied()).collect();
    gaps.sort();
    for (first, count) in gaps {
      match rs.missing_evid.last_mut() {
        Some(last) if last.0 as u64 + last.1 as u64 >= first as u64 => {
          // touching or overlapping (the latter only with duplicates)
          let end = (last.0 as u64 + last.1 as u64).max(first as u64 + count as u64);
          last.1  = (end - last.0 as u64) as u32;
        }
        _ => rs.missing_evid.push((first, count)),
      }
    }
    let mut n_empty = 0u64;
    for s in &parts {
      rs.n_frames += s.n_frames as u64;
      n_empty     += s.n_missing();
      rs.subruns.push(s.subrun);
      for source in &s.data_sources {
        if !rs.data_sources.contains(source) {
          rs.data_sources.push(*source);
        }
      }
    }
    rs.subruns.sort();
    rs.n_events      = rs.n_frames - n_empty;
    let n_ids        = rs.stop_event_id as i64 - rs.start_event_id as i64 + 1;
    rs.missing_evids = n_ids - rs.n_events as i64;
    // 0 means "no timestamp"
    let nonzero = |v : f64| if v == 0.0 { None } else { Some(v) };
    rs.start_gcu_time = parts.iter().filter_map(|s| nonzero(s.first_gcutime)).reduce(f64::min).unwrap_or(0.0);
    rs.stop_gcu_time  = parts.iter().filter_map(|s| nonzero(s.last_gcutime )).reduce(f64::max).unwrap_or(0.0);
    rs.start_gps_time = parts.iter().filter_map(|s| nonzero(s.first_gpstime)).reduce(f64::min).unwrap_or(0.0);
    rs.stop_gps_time  = parts.iter().filter_map(|s| nonzero(s.last_gpstime )).reduce(f64::max).unwrap_or(0.0);
    rs.calculate_rate();
    if !rs.files_without_footer.is_empty() {
      warn!("{} files of run {} have no footer, the RunSummary is incomplete!", rs.files_without_footer.len(), rs.run_id);
    }
    Some(rs)
  }

  /// Set runtime_h and avg_rate from the start/stop times
  /// and n_events. GPS times are preferred.
  pub fn calculate_rate(&mut self) {
    let runtime_s = if self.start_gps_time != 0.0 && self.stop_gps_time != 0.0 {
      self.stop_gps_time - self.start_gps_time
    } else {
      self.stop_gcu_time - self.start_gcu_time
    };
    self.runtime_h = runtime_s/3600.0;
    self.avg_rate  = if runtime_s > 0.0 { self.n_events as f64/runtime_s } else { 0.0 };
  }

  /// The total number of event ids with empty frames
  pub fn n_missing_empty(&self) -> u64 {
    self.missing_evid.iter().map(|gap| gap.1 as u64).sum()
  }

  /// The total number of event ids which are in no file
  pub fn n_uncovered(&self) -> u64 {
    self.uncovered.iter().map(|gap| gap.1 as u64).sum()
  }

  /// True if all files have a footer and the event id ranges
  /// of the files neither leave holes nor overlap
  pub fn is_complete(&self) -> bool {
    self.files_without_footer.is_empty() && self.uncovered.is_empty() && self.overlaps.is_empty()
  }

  /// Write the summary to a .toml file
  pub fn to_toml(&self, filename : &str) -> Result<(), io::Error> {
    let toml_string = toml::to_string(self).map_err(|err| io::Error::new(io::ErrorKind::InvalidData, err.to_string()))?;
    fs::write(filename, toml_string)
  }

  /// Load a summary from a .toml file. Fields which are not in
  /// the file (e.g. in files written by the python RunMeta) get
  /// their default value.
  pub fn from_toml(filename : &str) -> Result<Self, io::Error> {
    let toml_string = fs::read_to_string(filename)?;
    toml::from_str(&toml_string).map_err(|err| io::Error::new(io::ErrorKind::InvalidData, format!("Unable to load {}: {}", filename, err)))
  }
}

impl Default for RunSummary {
  fn default() -> Self {
    Self::new()
  }
}

impl fmt::Display for RunSummary {
  fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
    let mut repr = format!("<RunSummary (version:{}):", self.version);
    repr += &(format!("\n  Run ID               : {}", self.run_id));
    repr += &(format!("\n  Files                : {} ({} without footer)", self.files.len(), self.files_without_footer.len()));
    repr += &(format!("\n  Start/Stop [GPS]     : {} / {}", self.start_gps_time, self.stop_gps_time));
    repr += &(format!("\n  Start/Stop [GCU]     : {} / {}", self.start_gcu_time, self.stop_gcu_time));
    repr += &(format!("\n    -> Runtime [h]     : {:.2}", self.runtime_h));
    repr += &(format!("\n  Start/Stop Event ID  : {} / {}", self.start_event_id, self.stop_event_id));
    repr += &(format!("\n    -> NEvents         : {} ({} frames)", self.n_events, self.n_frames));
    repr += &(format!("\n    -> Missing         : {}", self.missing_evids));
    repr += &(format!("\n       empty frames    : {} in {} gaps", self.n_missing_empty(), self.missing_evid.len()));
    repr += &(format!("\n       in no file      : {} in {} gaps", self.n_uncovered(), self.uncovered.len()));
    if !self.overlaps.is_empty() {
      repr += &(format!("\n  !! Overlapping files : {} ranges", self.overlaps.len()));
    }
    repr += &(format!("\n  Triggers:"));
    repr += &(format!("\n    -> Tracks          : {}", self.n_track_trgs));
    repr += &(format!("\n    -> GAPS            : {}", self.n_gaps_trgs));
    repr += &(format!("\n  Average rate [Hz]    : {:.2}", self.avg_rate));
    if self.data_sources.len() > 0 {
      repr += "\n  Data sources         : [";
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

#[cfg(feature="pybindings")]
#[pymethods]
impl RunSummary {

  /// The total number of event ids with empty frames
  #[getter]
  #[pyo3(name="n_missing_empty")]
  fn n_missing_empty_py(&self) -> u64 {
    self.n_missing_empty()
  }

  /// The total number of event ids which are in no file
  #[getter]
  #[pyo3(name="n_uncovered")]
  fn n_uncovered_py(&self) -> u64 {
    self.n_uncovered()
  }

  /// All files have a footer, and the files neither leave
  /// holes nor overlap
  #[getter]
  #[pyo3(name="is_complete")]
  fn is_complete_py(&self) -> bool {
    self.is_complete()
  }

  /// Write the summary to a .toml file
  #[pyo3(name="to_toml")]
  fn to_toml_py(&self, filename : String) -> PyResult<()> {
    self.to_toml(&filename).map_err(|err| PyIOError::new_err(err.to_string()))
  }

  /// Load a summary from a .toml file (also the run<id>.meta.toml
  /// files written by the python RunMeta)
  #[staticmethod]
  #[pyo3(name="load")]
  fn load_py(filename : String) -> PyResult<Self> {
    Self::from_toml(&filename).map_err(|err| PyIOError::new_err(err.to_string()))
  }
}

#[cfg(feature="pybindings")]
pythonize!(RunSummary);

//---------------------------------------------------

#[cfg(test)]
mod tests {
  use super::*;

  fn file_summary(min : u32, max : u32, gaps : Vec<(u32, u32)>, gcutime : (f64, f64)) -> CRFileSummary {
    let mut s       = CRFileSummary::new();
    s.run_id        = 42;
    s.n_frames      = max - min + 1;
    s.min_evid      = min;
    s.max_evid      = max;
    s.first_gcutime = gcutime.0;
    s.last_gcutime  = gcutime.1;
    s.data_sources  = vec![GapsDataSource::TOFCPU];
    s.missing_evid  = gaps;
    s
  }

  fn fnames(n : usize) -> Vec<String> {
    (0..n).map(|k| format!("Run42_{}", k)).collect()
  }

  #[test]
  fn runsummary_combines_dense_files() {
    // the gap 18-22 runs across the file boundary
    let mut a = file_summary(10, 19, vec![(12, 2), (18, 2)], (100.0, 200.0));
    a.subrun  = 0;
    let mut b = file_summary(20, 29, vec![(20, 3)], (0.0, 300.0));
    b.subrun  = 1;
    b.data_sources.push(GapsDataSource::GCU);
    // given in the wrong order
    let rs = RunSummary::from_file_summaries(&fnames(2), &[Some(b), Some(a)]).unwrap();
    assert_eq!((rs.start_event_id, rs.stop_event_id), (10, 29));
    assert_eq!(rs.missing_evid, vec![(12, 2), (18, 5)]);
    assert_eq!((rs.n_frames, rs.n_events, rs.missing_evids), (20, 13, 7));
    assert!(rs.uncovered.is_empty() && rs.overlaps.is_empty());
    assert!(rs.is_complete());
    assert_eq!(rs.subruns, vec![0, 1]);
    assert_eq!(rs.data_sources, vec![GapsDataSource::TOFCPU, GapsDataSource::GCU]);
    // the 0 of the second file means "no time"
    assert_eq!((rs.start_gcu_time, rs.stop_gcu_time), (100.0, 300.0));
    assert_eq!(rs.avg_rate, 13.0/200.0);
  }

  #[test]
  fn runsummary_finds_holes_overlaps_and_missing_footers() {
    let a  = file_summary(10, 19, vec![], (1.0, 2.0));
    let b  = file_summary(25, 29, vec![], (3.0, 4.0));
    let c  = file_summary(28, 31, vec![], (5.0, 6.0));
    let rs = RunSummary::from_file_summaries(&fnames(4), &[Some(a), None, Some(b), Some(c)]).unwrap();
    assert_eq!(rs.uncovered, vec![(20, 5)]);
    assert_eq!(rs.overlaps, vec![(28, 2)]);
    assert_eq!(rs.files_without_footer, vec![String::from("Run42_1")]);
    // 22 ids, 19 frames, 2 of them duplicates
    assert_eq!(rs.missing_evids, 22 - 19);
    assert!(!rs.is_complete());
  }

  #[test]
  fn runsummary_without_footers() {
    assert_eq!(RunSummary::from_file_summaries(&fnames(2), &[None, None]), None);
  }

  #[test]
  #[should_panic(expected = "only valid for a single run")]
  fn runsummary_refuses_mixed_runs() {
    let a     = file_summary(10, 19, vec![], (1.0, 2.0));
    let mut b = file_summary(20, 29, vec![], (3.0, 4.0));
    b.run_id  = 43;
    RunSummary::from_file_summaries(&fnames(2), &[Some(a), Some(b)]);
  }

  #[test]
  fn runsummary_toml_roundtrip() {
    let a  = file_summary(10, 19, vec![(12, 2)], (1.0, 2.0));
    let b  = file_summary(25, 29, vec![], (3.0, 4.0));
    let rs = RunSummary::from_file_summaries(&fnames(2), &[Some(a), Some(b)]).unwrap();
    let dir   = tempfile::tempdir().unwrap();
    let fname = format!("{}/run42.meta.toml", dir.path().display());
    rs.to_toml(&fname).unwrap();
    assert_eq!(RunSummary::from_toml(&fname).unwrap(), rs);
  }

  #[test]
  fn runsummary_loads_python_runmeta() {
    // as written by gondola.run.RunMeta (note the integer 0 for a float)
    let runmeta = "start_gps_time = 0\nstop_gps_time = 1700000100.5\nstart_gcu_time = 1700000000.0\n\
                   stop_gcu_time = 1700000100.0\nrun_id = 10510\nstart_event_id = 5\nstop_event_id = 1000\n\
                   missing_evids = 3\nruntime_h = 0.0278\nn_events = 993\navg_rate = 9.93\n";
    let dir   = tempfile::tempdir().unwrap();
    let fname = format!("{}/run10510.meta.toml", dir.path().display());
    fs::write(&fname, runmeta).unwrap();
    let rs = RunSummary::from_toml(&fname).unwrap();
    assert_eq!((rs.run_id, rs.start_event_id, rs.stop_event_id, rs.n_events), (10510, 5, 1000, 993));
    assert_eq!((rs.start_gps_time, rs.missing_evids), (0.0, 3));
    assert!(rs.files.is_empty());
    // older RunMeta files don't have the trigger counts
    assert_eq!((rs.n_track_trgs, rs.n_gaps_trgs), (0, 0));
    let with_trgs : RunSummary = toml::from_str("n_track_trgs = 12\nn_gaps_trgs = 3\n").unwrap();
    assert_eq!((with_trgs.n_track_trgs, with_trgs.n_gaps_trgs), (12, 3));
  }

  #[test]
  fn runsummary_loads_empty_python_runmeta() {
    // RunMeta of a run without events, from an older bootstrap
    let runmeta = "start_gps_time = inf\nstop_gps_time = 0\nstart_gcu_time = inf\nstop_gcu_time = 0\n\
                   run_id = 4750\nstart_event_id = inf\nstop_event_id = 0\nmissing_evids = 0\n\
                   runtime_h = -inf\nn_events = 0\navg_rate = 0\n";
    let rs : RunSummary = toml::from_str(runmeta).unwrap();
    assert_eq!((rs.run_id, rs.start_event_id, rs.n_events), (4750, 0, 0));
    assert!(toml::from_str::<RunSummary>("start_event_id = 1.5").is_err());
  }

  /// Load all files listed in $RUNMETA_LIST (one path per line)
  #[test]
  #[ignore]
  fn runsummary_loads_all_runmeta_files() {
    let list = fs::read_to_string(env::var("RUNMETA_LIST").unwrap()).unwrap();
    let mut n_bad = 0;
    for fname in list.lines() {
      if let Err(err) = RunSummary::from_toml(fname) {
        println!("{}", err);
        n_bad += 1;
      }
    }
    println!("{} of {} files failed", n_bad, list.lines().count());
  }
}
