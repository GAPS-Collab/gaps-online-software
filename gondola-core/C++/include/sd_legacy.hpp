#ifdef BUILD_CXX_WITH_ROOT
#pragma once 

// These are the classes from simple det - enhanced with easy to use I/O 

#include <memory>
#include <limits>

#include "TObject.h"
#include "TVector3.h"
#include "TChain.h"
#include "TFile.h"
#include "TTree.h"
#include "TH1D.h" 
#include "TH2D.h"

#include "gondola_typedefs.hpp" 
#include "events/telemetry_event.hpp"
#include "events/mc_event.hpp"
#include "database.h"
#include "tracklet.hpp"

typedef i32 CFitStatusType;

namespace Crane { 
  namespace Calibration {
    class CRawHeader : public TObject {
      public:
        CRawHeader() {}
        
        u8  type;
        u32 timestamp;
        u16 counter;
        u16 length;
        
        u64 systime;
        u32 eventid;
        
        Vec<u64>  trk_eventtime;
        Vec<u64>  trk_eventid;
        Vec<u16>  trk_eventid_valid;
        Vec<u16>  trk_layer;
        Vec<u8>   tof_packettype;
        auto pretty_print() const -> std::string; 
        ClassDef(CRawHeader, 4);
    };
    
    class CRawTrk : public TObject {
  
      public:

        CRawTrk() {}
        
        u8       flag;
        u32      eventid;
        Vec<u64> eventtime;
        Vec<u8>  layer;
        Vec<u8>  row;
        Vec<u8>  module;
        Vec<u8>  channel;
        Vec<u16> adcdata;

        Vec<i32> hindex; // hit index inside CEventRec
        auto SetFlag(int bit, bool val ) -> void;
        auto fill_from_telemetry(gondola::TelemetryEvent* event) -> void;
        auto pretty_print() const -> std::string;
        
        ClassDef(CRawTrk, 4);
    };
  
    class CRawTofHits : public TObject {
      public:
        CRawTofHits() {}
        
        Vec<u8>  trigger_th  ;
        Vec<f64> timestamp48 ;
        Vec<u8>  paddle_id   ;
        Vec<f32> base_a      ;
        Vec<f32> base_b      ;
        Vec<f32> base_a_rms  ;
        Vec<f32> base_b_rms  ;
        Vec<f32> phase       ;
        Vec<f32> time_a      ;
        Vec<f32> time_b      ;
        Vec<f32> peak_a      ;
        Vec<f32> peak_b      ;
        Vec<f32> charge_a    ;
        Vec<f32> charge_b    ;
        Vec<f32> charge_min_i;
        Vec<f32> x_0         ;
        Vec<f32> t_0         ;

        Vec<f32> t_shift     ;
        Vec<i32> hindex      ; // hit index inside CEventRec
        // this needed to be added for tree raw
        Vec<f32> tot_low_a     ;
        Vec<f32> tot_low_b     ;
        Vec<f32> tot_high_a    ;
        Vec<f32> tot_high_b    ;
        Vec<f32> tot_slp_low_a ;
        Vec<f32> tot_slp_low_b ;
        Vec<f32> tot_slp_high_a;
        Vec<f32> tot_slp_high_b;
        auto pretty_print() const -> std::string;
        ClassDef(CRawTofHits, 10);
    };

    class CRawTrigger : public TObject {
      public:

        CRawTrigger() {}
        Vec<u8> mtb_link_ids   ; ///<       
        Vec<u8> dsi            ;
        Vec<u8> j              ;
        Vec<u8> ch             ;
        Vec<u8> th             ;
        Vec<u8> paddle_id      ;
        Vec<u8> trigger_sources;
        
        ClassDef(CRawTrigger, 3);
    };

    class CRawTofWFs : public TObject {
      public:

        CRawTofWFs() {}
        
        Vec<f64>                timestamp48 {}; 
        Vec<u8>                 rb_id       {};
        Vec<u8>                 rb_channel  {};
        Vec<Vec<u16>>           adc         {};
        Vec<Vec<f32>>           voltages    {};
        Vec<Vec<f32>>           times       {};
        Vec<i32>                paddle_id   {};
        
        Vec<Vec<u16>>           adc_9       {};
        Vec<Vec<f32>>           voltages_9  {};
        Vec<Vec<f32>>           times_9     {};
        ClassDef(CRawTofWFs, 6);
    };


    class CRawTof : public TObject {
  
      public:
        CRawTof() {}
        char         flag;
        u32          runid;                //MTB pkt
        u32          eventid;              //summary pkt
        u8           event_status;
        f64          timestamp48 ;         //summary pkt
        u32          timestamp ;          //MTB pkt ???
        u64          timestamp_gps48 ;    //MTB pkt
        u64          timestamp_abs48 ;    //MTB pkt

        CRawTofHits  hits;      ///< hits
        CRawTofWFs   wfs;       ///< waveforms
        CRawTrigger  trg;    // = CRawTrigger();      ///< trigger hits

        auto fill_from_telemetry(gondola::TelemetryEvent* event) -> void;
        auto pretty_print() const -> std::string; 
        ClassDef(CRawTof, 10);
    }; 
  }
}

// The default values of the following classes are the ones 
// of the respective Reset() methods in crane. 
// (crane's NANInt is std::numeric_limits<int>::quiet_NaN(), 
// which is 0)
class CEventBase : public TObject {
  public: 
    CEventBase() {}
 
    u32      runNumber_     = 0;
    u32      subRunNumber_  = 0;
    u32      eventNumber_   = 0;
    // upstream change in SD
    long int eventTime_     = 0;
    u32      eventId_       = 0;

    // generated primary
    f64       primaryBetaGenerated_              = std::numeric_limits<f64>::quiet_NaN();
    TVector3  primaryMomentumDirectionGenerated_ = TVector3(std::numeric_limits<f64>::quiet_NaN(),
                                                            std::numeric_limits<f64>::quiet_NaN(),
                                                            std::numeric_limits<f64>::quiet_NaN());
    f64       primaryKineticEnergyGenerated_     = 0;
    
    ClassDef(CEventBase, 13)
};

class CTrackBase : public TObject {
  public:
    CTrackBase() {}
  //protected:
    bool          Primary        = false;
    u32           TrackId        = 0;
    u32           VertexVolumeId = 0;
    TVector3      VertexPosition = TVector3(std::numeric_limits<f64>::quiet_NaN(),
                                            std::numeric_limits<f64>::quiet_NaN(),
                                            std::numeric_limits<f64>::quiet_NaN());
    u32           LastVolumeId   = 0;
    TVector3      LastPosition   = TVector3(std::numeric_limits<f64>::quiet_NaN(),
                                            std::numeric_limits<f64>::quiet_NaN(),
                                            std::numeric_limits<f64>::quiet_NaN());
    f64           ColumnDensity  = std::numeric_limits<f64>::quiet_NaN(); // column density [g/cm2]

    Vec<f64>      EnergyDeposition;
    Vec<f64>      GlobalTime;
    Vec<f64>      StepLength;
    Vec<u32>      VolumeId;
    Vec<TVector3> Position;
    Vec<TVector3> PositionResidual;
    Vec<TVector3> MomentumDirection;
    Vec<f64>      Depth; // column density [g/cm2]
    Vec<f64>      ColumnDensityUntilStep; // column density [g/cm2]
    
    ClassDef(CTrackBase, 5);
};

enum class CGeant4ProcessType {
   NOTDEFINED        = 0,
   TRANSPORTATION    = 10,
   ELECTROMAGNETIC   = 20,
   OPTICAL           = 30,
   HADRONIC          = 40,
   PHOTOLEPTONHADRON = 50,
   DECAY             = 60,
   GENERAL           = 70,
   PARAMETRISATION   = 80,
   USERDEFINED       = 90,
   PARALLEL          = 100,
   PHONON            = 110,
   UCN               = 120,
};

class CTrackMc : public CTrackBase {

  public:
    CTrackMc() {};
    //virtual ~CTrackMc();
    
    auto pretty_print() const -> std::string;
    
    i32 Pdg                 = 0;
    u32 ParentId            = 0;
    f64 VertexKineticEnergy = std::numeric_limits<f64>::quiet_NaN();
    CGeant4ProcessType    ProcessType = CGeant4ProcessType::NOTDEFINED;    
    
    Vec<f64>      KineticEnergy;
    Vec<f64>      PreKineticEnergy;    
    Vec<i32>      PreStepStatus;
    Vec<i32>      PostStepStatus;
    Vec<TVector3> PreMomentumDirection;       

    ClassDefOverride(CTrackMc, 3); 
};

class CEventMc : public CEventBase {
  public:

    CEventMc() {};
    //virtual ~CEventMc();
    
    auto pretty_print() const -> std::string;
    auto get_primary()  const -> gondola::Tracklet;
    /// Delete all tracks and clear all fields, as 
    /// crane's CEventMc::Reset 
    auto reset() -> void;
    
    // injection paramaters
    TVector3 primaryPosition_             = TVector3(std::numeric_limits<f64>::quiet_NaN(),
                                                     std::numeric_limits<f64>::quiet_NaN(),
                                                     std::numeric_limits<f64>::quiet_NaN());
    f64      primaryTime_                 = std::numeric_limits<f64>::quiet_NaN();
    i32      primaryPdg_                  = 0;
    f64      primaryStoppingKineticEnergy_ = std::numeric_limits<f64>::quiet_NaN();    

    u32      randomSeed_                  = 0;
    
    // stopping
    i32      primaryStoppingVolume_       = 0;
    TVector3 primaryStoppingPosition_     = TVector3(std::numeric_limits<f64>::quiet_NaN(),
                                                     std::numeric_limits<f64>::quiet_NaN(),
                                                     std::numeric_limits<f64>::quiet_NaN());
    f64      primaryStoppingTime_         = std::numeric_limits<f64>::quiet_NaN();

    Vec<i32> hitTrackIndex_;    

    Vec<CTrackMc*> tracks_;
    
    // hits
    // these 4 quantities represent the hits
    Vec<f64>      totalEnergyDeposition_;
    Vec<TVector3> meanPosition_;
    Vec<i32>      volumeId_;
    Vec<f64>      time_;
    
    ClassDefOverride(CEventMc, 8)
};

class CTrackRec : public CTrackBase {
  public: 
    CTrackRec() {}
  
    auto pretty_print() const -> std::string;
  private:
    bool Used; ///< true if track is used in vertex fit
    bool Associated;

    f64  Chi2;
    i32  Ndof;
    CFitStatusType FitStatus; ///< 1 -> ok, -1 -> error
    
    ClassDefOverride(CTrackRec, 7);
};

class GRecoHit : public TObject { 
  public: 
    GRecoHit() {}
    // getters for compatibility - not sure if 
    // changing the private members to public 
    // will cause any issues
    auto GetVolId() const -> u32;
    auto GetEDep()  const -> f64;
    auto GetPos()   const -> TVector3;
    auto GetTime()  const -> f64;
    auto GetIdx()   const -> i32;
    auto pretty_print() const -> std::string;
  public:  
    u32 volume_id_;
    f64 energydep_;
    TVector3 hit_position_;
    f64 hit_time_;
    i32 index_; ///< hit index in input CEventRec vectors
    
    ClassDef(GRecoHit, 5);
};  
typedef Vec<GRecoHit> GRecoHitSeries;

class CEventRec : public CEventBase {
  
  // This is the actual compatibility layer. 
  // Populate a CEventRec object from a 
  // MergedEvent
  public:
    
    auto fill_from_telemetry(gondola::TelemetryEvent* event,
                             u8  packet_type,
                             f64 gcutime,
                             const gondola::TofPaddleMap& pmap,
                             const gondola::TrkStripMap& smap,
                             const gondola::DsiJChnPaddleIdMap& lgmap,
                             Crane::Calibration::CRawTrk* raw_trk,
                             Crane::Calibration::CRawTof* raw_tof,
                             const bool apply_elena_cut=true,
                             const double mev_cut = 0.4,
                             const bool use_corrected_edep = false) -> void;
    auto to_telemetry(HashMap<u32, u32> const &hid_vid_map) -> gondola::TelemetryEvent;
    
    auto get_tof_energies()             const -> Vec<f32>;
    auto get_trk_energies()             const -> Vec<f32>;
    auto pretty_print()                 const -> std::string;
    auto get_primary()                  const -> Option<gondola::Tracklet>;
    auto has_primary()                  const -> bool;
    auto GetGPSTime()                   const -> f64;
    auto ListAvailableReconstructions() const -> Vec<std::string>;  
    auto GetPrimaryTrack()              const -> CTrackRec*;

  public:
    CEventRec() {}
    
    std::vector<unsigned char>             trigger_sources  {};
    std::vector<unsigned int>              trigger_vids     {};
    
    std::string                            activeReco_;
    std::vector<int>                       event_quality;     
    std::map<std::string,TVector3>         primaryStoppingPosition_;
    std::map<std::string,u32>              primaryStoppingVolume_;
    std::map<std::string,f64>              primaryStoppingTime_;
    std::map<std::string,f64>              primaryBeta_;
    std::map<std::string,f64>              primaryBetaError_;///< error on measured beta (needed to calculate uncertainty on estimated primary mass)
    std::map<std::string,TVector3>         primaryMomentumDirection_;
    std::map<std::string,Vec<f64>>         primaryEnergyDepositions_; 
    std::map<std::string,Vec<i32>>         HitTrackIndex; ///< track index of the associated track
    std::map<std::string,f64>              Chi2; ///< chi2 of vertex fit
    std::map<std::string,i32>              Ndof; ///< ndof of vertex fit
    std::map<std::string,Vec<f64>>         ParCov; ///< covariance matrix of vertex fit parameters
    std::map<std::string,CFitStatusType>   FitStatus; ///< fit status of vertex fit

    std::map<std::string,Vec<f64>>         SdFitPar; ///< slowdown fit parameters {range, Ekin}
    std::map<std::string,Vec<f64>>         SdFitErr; ///< slowdown fit errors
    std::map<std::string,f64>              SdFitChi2  ; ///< slowdown fit chi-square
    std::map<std::string,i32>              SdFitNdof  ; ///< slowdown fit # of degrees of freedom
    GRecoHitSeries hitseries_              = Vec<GRecoHit>({});

    std::map<std::string, Vec<CTrackRec*>> Tracks;
    Vec<std::string>                       registeredRecos_;
 
    // newer stuff (v26.03)
    i32                                    PacketType;

    u32                                    gps_time_lower_  = 0;
    u16                                    gps_time_upper_  = 0; 
    
    // newer stuff (v26.08)
    f32                                    altitude_        = 0;
    f32                                    longitude_       = 0;
    f32                                    latitude_        = 0;
    f32                                    geo_cutoff_      = 0;


    ClassDefOverride(CEventRec, 18)
};


class GSimulationParameter : public TObject {
  public:
    /// Books the primary histograms with crane's binning and sets
    /// the other fields to crane's defaults (GSimulationParameter::Reset)
    GSimulationParameter();
    ~GSimulationParameter();
    /// Fill the histograms of the generated primaries, as crane's 
    /// FillPrimaryHistograms (kinetic energy in MeV, cos_zen is the 
    /// z component of the primary direction)
    auto fill_generated(f64 beta, f64 kinetic_energy, f64 cos_zen) -> void;
    /// The same for primaries of triggered events, as crane's 
    /// FillPrimaryTriggeredHistograms
    auto fill_triggered(f64 beta, f64 kinetic_energy, f64 cos_zen) -> void;
    int runId_;
    int subRunId_;
    std::string productionHostName_;
    std::string G4version_;
    std::string physicsList_;
    std::vector<std::string> CraneVersion_;
    int randomSeed_;
    int triggerLevel_;
    bool UseTrigger;
    bool UseDigitizer;
    TH1D HPrimaryBetaGenerated;
    TH2D HPrimaryCosZenBetaGenerated;
    TH2D HPrimaryCosZenLogEGenerated;

    // the same as above, but only for triggered events
    TH1D HPrimaryBetaTriggered;
    TH2D HPrimaryCosZenBetaTriggered;
    TH2D HPrimaryCosZenLogETriggered;

    bool        UniformBeta;
    double      PrimaryBetaLow;
    double      PrimaryBetaHigh;
    bool        PrimaryIsotropic;
    int         PrimaryIsotropicUpDownAll;
    double      PrimaryLimit;
    bool        PrimaryFile;
    TString     PrimaryFileName;
    bool        UniformLogE;
    double      PrimaryLogELow;
    double      PrimaryLogEHigh;
    int         PrimaryPdg;
    int         nEventsGeneratedPerFile_;
    
    std::map<unsigned int, bool> VolumeIdAliveMap;

    ClassDef(GSimulationParameter, 14)
};

//------------------------------------------------
// Reconstruction classes

namespace Crane{
  namespace Reconstruction {
    namespace TrackFit {
      
      typedef GRecoHit GDataHit;
      class Plane {
        public:
          Plane() {}
          f64 a, b, c, d;        //the (a, b, c, d) in a*x + b*y + c*z + d = 0.
      };
      
      class ReferencePlane : public Plane {
        public:
          ReferencePlane() {}
          TVector3 origin_;
          TVector3 orientation_;
      };
      
      class GDataPar {
    
        public:
          GDataPar(){}
          ReferencePlane par_ref_plane_; ///<reference system
          Vec<f64>       par_;           ///< state vector
          Vec<f64>       par_cov_;       ///< state vector covariance matrix
          
          f64            chi2_;
          i32            ndof_;
      };
      
      class GDataTime : public GDataPar {
        public:
          GDataTime() {}
          //friend class GFitLine;
          //friend class GFitTime;
          //friend class GDataTrack;
      };
      
      class GDataLine : public GDataPar {
        public:
          GDataLine() {}

          //friend class GFitLine;
          //friend class GFitStar;
          //friend class GDataTrack;
      };

      class GDataDEDX : public GDataPar {
        public:
          GDataDEDX(){}

          u16 par_type_; // = -1;
      };
      
      class GDataDEDX_NRS : public GDataDEDX {
        public:
      };

      class GDataPoint {
        public:
          GDataPoint() {}

          Vec<GDataHit>  hits_; ///< vector of hits
          ReferencePlane volume_plane_; ///< measured position and detection plane

          u64      hit_energy_       ;
          u64      hit_time_         ;
          u64      hit_energy_err_   ;
          u64      hit_time_err_     ;
          TVector3 hit_position_err_ ;
          char     flag_             ;
      };
      
      using GTrajectoryPoint = std::pair<f64,f64>;///< evaluated (pathlength,time) along a give trajectory
      // FIXME - this is a bug in Elena's code. It seems this is intended to 
      // inherit from TObject 
      class GDataTrack {
        public:
          GDataTrack() {}

          //friend class GFitDEDX;
          //friend class GFitLine;
          //friend class GFitTime;
          //friend class GFindVertex;

          char                   flag_;///< flag to mask/tag the track
          Vec<GDataPoint>        vxyz_; ///< associated points + errors
          GDataLine              pline_; ///< interpolated line + errors
          GDataTime              ptime_; ///< t0,beta + errors
          GDataDEDX              *pdedx_; ///< E0,R + errors
          Vec<GTrajectoryPoint>  vxyz_eval_; ///< calculated pathlength & time
          Vec<f64>               dedx_;       ///< dE/dx
          Vec<f64>               xdepth_;     ///<integrated material
          Vec<f64>               dedx_eval_;  ///< calculated dE/dx 
          GTrajectoryPoint       start_eval_;
          GTrajectoryPoint       stop_eval_;
            
          //ClassDef(GDataTrack,1);
      };

      class GDataVertex : public GDataPar {
        public:
          GDataVertex() {}

          std::pair<f64,f64> time_  ;//FIX TEMPORANEO MESSO A MANO QUI
          std::pair<f64,f64> xdepth_;// FIX TEMPORANEO MESSO A MANO QUI
      };

      class GDataEvent : public TObject {
        public:

          GDataEvent() {}
    
          i32 status_;
          Vec<GDataPoint> points_; ///< all points
          Vec<GDataTrack> tracks_; ///< all reconstructed tracks
          GDataVertex vertex_;             ///< reconstructed vertex

          ClassDef(GDataEvent,1);
      };
    }// end of namespace TrackFit
  } // end of namespace Reconstruction
} // end of namespace Crane

//-------------------------------------------------------------
// END OF SIMPLEDET CLASSES
//-------------------------------------------------------------

namespace gondola {

  auto read_sd_legacy_example(std::string filename) -> void; 
  
  /// Read SimpleDet Root files and emit 
  /// MergedEvents
  struct SDRootReader {
    //! Create a new reader with a single file as input 
    SDRootReader(std::string fname, bool is_mc = false);
    ~SDRootReader();
    auto get_event(u64 event_idx) -> void; 
    auto get_event_tof_energies(u64 event_idx) -> Vec<f32>; 
    auto get_event_trk_energies(u64 event_idx) -> Vec<f32>; 
    auto get_primary(u64 event_idx)            -> Option<Tracklet>;
    
    /// Calculate a very crude beta estimate. This uses only the first inner 
    /// and the first outer tof hit
    auto get_simple_beta(u64 event_id)         -> f32;
    
    /// Get all energy depositions on all Mc tracks for this event
    /// These will only work if the underlying CEvent is a Mc event
    auto get_mc_tracks_edeps(u64 event_id)     -> Vec<f32>;
    
    /// Get all energy depositions on all Mc tracks only for the TOF
    auto get_mc_tracks_edeps_trk(u64 event_id)     -> Vec<f32>;
    
    /// Get all energy depositions on all Mc tracks only for the TOF
    auto get_mc_tracks_edeps_tof(u64 event_id)     -> Vec<f32>;
    
    
    //auto trk_energy_response(u16 adc, u8 layer, u8 row, u8 module, u8 channel) -> double;
    std::string filename = "";
    bool is_mc           = false;
    // root just hates modern memory management
    TChain* tchain                           = nullptr;
    TChain* mc_tchain                        = nullptr;
    u64 nevents_total                        = 0;
    CEventRec* event                         = nullptr;
    CEventMc*  mc_event                      = nullptr;
    Crane::Calibration::CRawTrk*   rawtrk    = nullptr;
    Crane::Calibration::CRawTof*   rawtof    = nullptr;
    Crane::Calibration::CRawHeader* rawhd    = nullptr;
    TChain* raw_tree                         = nullptr;
    HashMap<u32,u32> paddle_vid_hid_map; 
  };
  
  struct SDRootWriter {
    /// # Arguments:
    ///   * write_sim : also write the TreeMc (see add_mc_event)
    SDRootWriter(std::string fname, std::string geo_file = "", std::string file_mode = "RECREATE", bool write_sim = false);
    ~SDRootWriter();

    /// Write events to the root tree. Writing to TreeRec and TreeRaw is 
    /// supported
    auto add_event(TelemetryEvent* ev, TelemetryEvent* ev_for_raw, u8 packet_type, f64 gcutime, bool use_corrected_edep = false, f32 tracker_cut = 0.4 ) -> void;
    /// Set the run id, host and version of the SimulationParameter 
    /// tree. The tree is written when the writer is destroyed, so 
    /// that the primary histograms (add_sim_primary) are complete.
    auto write_sdpar(u32 run_id, std::string hostname, std::string crane_version) -> void; 
    /// Fill the primary of a simulated event into the histograms of 
    /// the SimulationParameter tree, as crane does in the simulation 
    /// for the acceptance. Call it for every generated event, also 
    /// the ones which did not trigger (simulated with 
    /// digi_write_untriggered_primary = true).
    ///
    /// # Arguments:
    ///   * triggered : the event passed the trigger, its primary 
    ///                 also goes into the Triggered histograms
    auto add_sim_primary(const McEvent& ev, bool triggered) -> void;
    /// The settings of the primary generator and the simulation, 
    /// in crane's conventions (e.g. limit is the half length of 
    /// the injection cube in cm, up_down_all -1 for downgoing only)
    auto set_generator(bool uniform_beta, f64 beta_low, f64 beta_high,
                       bool uniform_log_e, f64 log_e_low, f64 log_e_high,
                       bool isotropic, i32 up_down_all, f64 limit, i32 pdg,
                       bool use_trigger, bool use_digitizer, 
                       std::string g4_version, std::string physics_list) -> void;
    /// Convert a gaps-online-software McEvent and write it as CEventMc
    /// to the TreeMc. 
    ///
    /// This follows crane's SimpleDetEventAction::SaveRoot, with one 
    /// deliberate difference: the hit position (meanPosition_) is the 
    /// energy weighted mean of the steps in the volume. Crane 
    /// weights with the running sum of the energy on top 
    /// ("combinedMeanPos += h.GetPosition()*combinedEDep", where the 
    /// position is already multiplied by the step energy), so its 
    /// meanPosition_ values are distorted.
    ///
    /// The TreeMc entries have to stay aligned with the TreeRec, so 
    /// call add_mc_event once for every add_event (and vice versa).
    /// Requires write_sim = true in the constructor.
    auto add_mc_event(const McEvent& ev) -> void;
    std::string filename                       = "";
    // root just hates modern memory management
    TChain*                          tchain    = nullptr;
    TFile*                      output_file    = nullptr;
    u64                       nevents_total    = 0;
    CEventRec*                        event    = nullptr;
    CEventMc*                      mc_event    = nullptr;
    Crane::Calibration::CRawTrk*     rawtrk    = nullptr;
    Crane::Calibration::CRawTof*     rawtof    = nullptr;
    Crane::Calibration::CRawHeader*  rawhd     = nullptr;
    GSimulationParameter*            par       = nullptr;
    TTree*                           reco_tree = nullptr;
    TTree*                           raw_tree  = nullptr;
    TTree*                           par_tree  = nullptr;
    TTree*                           sim_tree  = nullptr;
    TofPaddleMap                     pmap      = {};
    TrkStripMap                      smap      = {};
    DsiJChnPaddleIdMap               lgmap     = {};
  };
}

#endif
