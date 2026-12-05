#ifndef CARASPACE_H_INCLUDED
#define CARASPACE_H_INCLUDED
#include <iostream>
#include <fstream>
#include <cmath>
#include <array>

#include <memory>
#include "gondola_typedefs.hpp"
#include "packets/tof_packet.h"
#include "events/tracker_hit.hpp"
#include "telemetry_dataclasses.hpp"
#include "io/telemetry_reader.hpp"
#include "calibration.h"
#include "errors.hpp"
#include "result/result.h"
#include "database.h"


namespace gondola {

  /// byte representation of a string to be used with 
  /// to_bytestream methods
  auto string_to_bytes(std::string value) -> Vec<u8>; 

  /// A standardized way to tag files with run id/subrun id/ timestamp 
  auto get_runfilename(u32 run, u32 subrun, bool is_sim, Option<std::string> timestamp) -> std::string;

  /// These are objects which can be stored in a caraspace frame  
  enum class CRFrameObjectType : u8 {
    Unknown           = 0,
    TofPacket         = 10,
    TelemetryPacket   = 20,
    McTree            = 30,
    CRFrameHeader     = 40,
    CRFileSummary     = 50,
  };
  
  /// GAPS specific - gaps data source. This can be data 
  /// from various disks or telemetry 
  enum class GapsDataSource : u8 {
    /// default/unknown (usually fallback for issues)
    Unknown           = 0,
    /// In-flight general computer 
    GCU               = 10,
    /// In-flight tracker computer 
    AUXGCU            = 20,
    /// In-flight tof computer 
    TOFCPU            = 30,
    /// Data sent over starlink (in general all telemetry, but 
    /// we only used starlink) 
    TELEMETRY         = 40,
  };

  /// What kind of data is stored in a frame
  enum class CRFrameType : u8 {
    /// default/unknown (usually fallback for issues)
    Unknown           = 0,
    /// Information about the current run 
    RunInfo           = 10,
    /// special representation of .gdml geometry 
    Geometry          = 20,
    /// calibration data - either tracker, tof or both
    Calibration       = 30,
    /// Status - special information about detector status 
    DetectorStatus    = 40,
    /// monitoring data, this frame does not contain any 
    /// physics events/packets 
    Monitoring        = 50,
    /// regular (good physics data) 
    Physics           = 100,
  };

  /// The name under which the CRFrameHeader is stored in a frame
  inline const std::string CRFRAMEHEADER_NAME  = "header";
  /// The name under which the CRFileSummary is stored in the footer frame
  inline const std::string CRFILESUMMARY_NAME  = "file_summary";
  /// Marks the end of a file which has a footer
  inline constexpr std::array<u8, 4> CRFILESUMMARY_MAGIC = {'C', 'R', 'F', 'S'};

  /// Meta information about what a frame contains. 
  /// Same as CRFrameHeader in the rust library.
  ///
  /// Layout (little endian): 
  ///   HEAD (2) | version (1) | is_event (1) | run_id (2) | event_id (4) |
  ///   frame_id (4) | frame_type (1) | n_sources (1) | sources (n_sources) | TAIL (2)
  struct CRFrameHeader {
    static constexpr u16 HEAD = 0xAAAA;
    static constexpr u16 TAIL = 0x5555;
    /// size without data sources, including HEAD and TAIL
    static constexpr usize FIXED_SIZE = 18;

    /// The version of this frame, needs to be compatible with 
    /// CRReader/Writer 
    u8                  version      = 0;
    /// Does this frame contain (physics/calibration) event data?
    bool                is_event     = false;
    /// Run id (if applicable) 
    u16                 run_id       = 0;
    /// Event id (if applicable) 
    u32                 event_id     = 0;
    /// Frame id - increasing per frame, no frame id shall be missing
    u32                 frame_id     = 0;
    /// What kind of data is stored in this frame? 
    CRFrameType         frame_type   = CRFrameType::Unknown;
    /// What data sources does this frame contain? 
    Vec<GapsDataSource> data_sources = {};

    /// Append a data source. Each data source can only be 
    /// present once, a source which is already there is 
    /// not added again.
    auto add_datasource(GapsDataSource source) -> void;
    auto to_bytestream() const -> Vec<u8>;
    static auto from_bytestream(const Vec<u8> &stream, usize &pos)
      -> result::Result<CRFrameHeader, IOError>;
    auto to_string() const -> std::string;
  };

  /// Meta information about a whole caraspace file, stored 
  /// in the last frame of a file (the "footer").
  /// Same as CRFileSummary in the rust library.
  ///
  /// Every file with a footer ends with the same 18 bytes:
  ///
  /// `magic (4) | footer_len (8) | TAIL (2) | CRFrameObject TAIL (2) | CRFrame TAIL (2)`
  ///
  /// so the footer can be found by reading the last 18 bytes
  /// of a file and jumping back footer_len bytes.
  struct CRFileSummary {
    static constexpr u16 HEAD = 0xAAAA;
    static constexpr u16 TAIL = 0x5555;
    /// The last bytes of a file with a footer: magic, 
    /// footer_len and three tails
    static constexpr usize TRAILER_SIZE = 4 + 8 + 2 + 2 + 2;
    /// Serialized size without data sources and gaps,
    /// including HEAD and TAIL
    static constexpr usize FIXED_SIZE   = 2 + 1 + 4 + 8 + 4 + 4 + 4 + 8 + 8 + 8 + 8 + 1 + 4 + 4 + 8 + 2;

    /// The version of the summary
    u8                  version       = 0;
    /// Run id of the frames in this file
    u32                 run_id        = 0;
    /// Subrun id (number of the file within the run)
    u64                 subrun        = 0;
    /// Number of frames in this file, including empty
    /// frames, but without the footer frame itself
    u32                 n_frames      = 0;
    /// Smallest event id in this file (only meaningful if n_frames > 0)
    u32                 min_evid      = 0;
    /// Largest event id in this file (only meaningful if n_frames > 0)
    u32                 max_evid      = 0;
    /// GCU time of the first frame with a timestamp (0 if there is none)
    f64                 first_gcutime = 0;
    /// GCU time of the last frame with a timestamp (0 if there is none)
    f64                 last_gcutime  = 0;
    /// GPS time of the first frame with a GPS timestamp (0 if there is none)
    f64                 first_gpstime = 0;
    /// GPS time of the last frame with a GPS timestamp (0 if there is none)
    f64                 last_gpstime  = 0;
    /// All data sources which appear in the frames of this file
    Vec<GapsDataSource> data_sources  = {};
    /// Clusters of missing event ids, filled by empty frames:
    /// (first missing event id, number of missing ids)
    Vec<std::pair<u32, u32>> missing_evid = {};
    /// Size of the whole footer frame in bytes
    u64                 footer_len    = 0;

    /// The total number of missing event ids
    auto n_missing() const -> u64;
    /// The complete footer frame, ready to be appended 
    /// to a file. footer_len is set to its size.
    auto to_footer() const -> Vec<u8>;
    /// Check the last bytes of a file for a footer. 
    ///
    /// # Arguments:
    ///   * trailer : The last TRAILER_SIZE (or more) bytes of a file
    ///
    /// # Returns:
    ///   The size of the footer frame, or None if the file 
    ///   does not have a footer
    static auto footer_len_from_trailer(const Vec<u8> &trailer) -> Option<u64>;
    auto to_bytestream() const -> Vec<u8>;
    static auto from_bytestream(const Vec<u8> &stream, usize &pos)
      -> result::Result<CRFileSummary, IOError>;
    auto to_string() const -> std::string;
  };
  
  typedef std::map<std::string, std::tuple<u64, CRFrameObjectType>> CRFrameIndex;

  struct CRFrameObject {
    static constexpr u16 HEAD = 0xAAAA;
    static constexpr u16 TAIL = 0x5555;
    
    u8 version              = 0;
    CRFrameObjectType ftype = CRFrameObjectType::Unknown;
    Vec<u8> payload         = {};
 
    auto to_bytestream() const -> Vec<u8>;

    /// Decode a serializable from a bytestream  
    static auto from_bytestream(Vec<u8> stream, usize &pos) -> CRFrameObject;
     
    /// string representation for printing
    auto to_string() -> std::string;
  };

  struct CRFrame {
    static constexpr u16 HEAD = 0xAAAA;
    static constexpr u16 TAIL = 0x5555;
      
    /// Decode a frame from a bytestream. pos is set behind 
    /// the TAIL of the frame.
    static auto from_bytestream(const Vec<u8> &stream, usize &pos)
      -> result::Result<CRFrame, IOError>;
    
    CRFrameIndex index;
    Vec<u8>      bytestorage = {};
    
    static auto parse_index(Vec<u8> stream, usize &pos) -> std::map<std::string, std::tuple<u64, CRFrameObjectType>>;
    
    auto to_string()               const -> std::string;
    auto serialize_index()         const -> Vec<u8>;
    auto put_fobject(CRFrameObject const &fobj, std::string) -> void; 

    /// extract a tofpacket if this frame object is of the correct type
    auto get_tofpacket(std::string name)       const -> result::Result<TofPacket,IOError>;
    auto get_telemetrypacket(std::string name) const -> TelemetryPacket;
 
    /// get all tracker hits across multiple events in the same frame 
    auto get_trackerhitseries(Option<std::string> name) const -> result::Result<Vec<TrkHit>,IOError>; 
    /// to write data on disk 
    auto to_bytestream()                 const -> Vec<u8>;

    /// Is there an object with this name in the frame?
    auto has(const std::string &name)    const -> bool;
    /// Get the CRFrameObject with this name
    auto get_fobject(const std::string &name) const -> result::Result<CRFrameObject, IOError>;
    /// Remove the object with this name from the frame. 
    /// Returns false if there is no such object
    auto remove(const std::string &name) -> bool;
    /// The CRFrameHeader of this frame, if it has one 
    /// (stored under CRFRAMEHEADER_NAME)
    auto get_header()                    const -> Option<CRFrameHeader>;
    /// Store a CRFrameHeader in this frame. An existing 
    /// header is replaced
    auto put_header(const CRFrameHeader &header) -> void;
    /// An empty frame only contains a CRFrameHeader. It 
    /// stands for an event which is missing in the data
    auto is_empty_event()                const -> bool;
    /// Add a data source to the CRFrameHeader of this frame. 
    /// Returns false if the frame does not have a header
    auto add_datasource(GapsDataSource source) -> bool;
  };

  struct CRWriter {
    CRWriter(std::string file_path, std::string filename, u32 run_id, Option<u32> subrun_id, Option<String> timestamp);  
    std::ofstream  file                 ;
    std::string    file_path            ;
    usize          frames_per_file =   0;
    // Set the default to 420MB
    usize          mbytes_per_file = 420;
    std::string    file_name           ;
    u32            run_id          =   0;
    u32            subrun_id       =   0;
    usize          file_id         =   0; 
    usize          n_frames        =   0; 
    usize          file_nbytes_wr  =   0; 
    Option<String> file_timestamp  =   None;

    /// Adds any frame and will write it to disk
    auto add_frame(const CRFrame& frame)       -> void; 
    /// Create a new file and use that for subsequent writing 
    auto new_file(Option<String>, bool is_sim) -> void;
  };

  struct CRReader {
    CRReader();
    CRReader(std::string pathname);
    CRReader(const CRReader&) = delete;
   
    /// Read files from a given pathname, this can be 
    /// a single file as well. If the files are 
    /// telemetry files, we will automatically switch 
    /// to using TelemetryPacketReader under the hood 
    auto set_path(std:: string pathname) -> void;
    /// Walk over the file, and return the next frame
    /// as saved in the file. 
    ///
    /// Advaces all internal position markers. If the 
    /// last frame is reached, an exception will be risen.
    /// After the reader is exhausted, is has to be 
    /// re-initialized
    auto get_next_frame()       -> CRFrame;
    auto get_filenames()  const -> Vec<std::string>;
    /// All packets have been read from the file. 
    /// If they should be read again, the reader 
    /// has to be created again
    auto is_exhausted()   const -> bool;
    /// The number of files this reader has read
    /// from the file
    auto n_packets_read() const -> bool;
    /// get the RBCalibration map
    /// the paramter is the number of RBs we expect in this run
    auto get_rbcalibrations(u8 n_rb) -> RBCalibrationMap;     

    /// Has this been created from telemetry dirctly? 
    auto is_from_telemetry() const -> bool;

    /// An index of seen TelemetryPacketTypes in CRFrames. This might 
    /// be of limited use in case that this reader has been run over 
    /// L0 files, but this feature might get implemented in the future.
    auto get_telemetry_packet_index() const -> const HashMap<TelemetryPacketType, u64> &;

    /// In case we are reading from bin files, we can run the underlying TelemetryPacketReader 
    /// in cached mode, which will allow us to have all packets sorted by time and packet header 
    /// counter in memory. A call to ::cache_telemetry_first right after the instanciation of 
    /// a CRReader will trigger the underlying TelemetryPacketReader to go through the caching 
    /// process. After that, the created frames will be sorted in time and by counter value 
    ///
    /// This has ONLY an effect if we are reading .bin files! 
    auto cache_telemetry_first() -> void;

    /// The summaries from the footers of the files, in the 
    /// same order as get_filenames (None for files without 
    /// a footer, e.g. older files)
    auto get_summaries()       const -> const Vec<Option<CRFileSummary>>&;
    /// The summary of the file which is currently read
    auto get_current_summary() const -> Option<CRFileSummary>;

    /// Read the summary from the footer of a file 
    ///
    /// # Returns:
    ///   * Ok(None)                        : the file does not have a footer
    ///   * Ok(Some((summary, footer_pos))) : the summary and the position 
    ///                                       where the footer starts
    ///   * Err                             : the file has a footer, but it 
    ///                                       is broken
    static auto read_summary(const std::string &filename)
      -> result::Result<Option<std::pair<CRFileSummary, u64>>, IOError>;

  private:  
    TofPaddleMap paddles_          ; 
    bool               exhausted_        ;
    usize              n_packets_read_   ;
    Vec<std::string>   filenames_        ;
    std::ifstream      stream_file_      ;
    usize              fileindex_        ;
    /// The summaries from the footers, see get_summaries
    Vec<Option<CRFileSummary>> summaries_    ;
    /// Where the footer starts in each file. Reading of a 
    /// file stops there, so the footer is not returned as a frame
    Vec<Option<u64>>   footer_starts_    ;
    auto               prime_next_file_() -> void;
    /// Has the reader reached the footer of the current file?
    auto               at_footer_()      -> bool;
    /// A "cheat". We can internally rewire CRReader 
    /// to use TelemetryPacketReader instead. This 
    /// will then emit frames with only TelemetryPackets
    /// inside 
    bool             is_from_telemetry_;
    std::unique_ptr<TelemetryPacketReader> telly_reader_;
  };
}
#endif
