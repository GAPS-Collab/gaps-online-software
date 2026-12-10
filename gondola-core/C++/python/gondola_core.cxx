// This file is part of gaps-online-software and published 
// under the GPLv3 license

#include <memory> 

#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>
#include <nanobind/stl/shared_ptr.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/pair.h>

#include "version.h"
#include "sd_legacy.hpp" 
#include "io.hpp" 
#include "caraspace.hpp"
#include "telemetry_dataclasses.hpp"
#include "packets/telemetry_packet.hpp"
#include "io/telemetry_reader.hpp"
#include "calibration.h"
#include "tracklet.hpp"

namespace nb  = nanobind;
namespace g   = gondola;

using namespace nb::literals;

// helper to allow returning a tuple from seperately 
// stored members for x,y,z coordinates
nb::tuple get_coordinates(f32 x, f32 y, f32 z) {
  return nb::make_tuple(x, y, z);
}

NB_MODULE(gondola_cxx, m) {

  // the gaps-online-software version, e.g. "0.12.37" 
  // (see the generated gondola_version.hpp)
  m.attr("__version__") = GONDOLA_VERSION_STRING;

  nb::enum_<g::EventStatus>(m, "EventStatus") 
    .value("Unknown"               , g::EventStatus::Unknown) 
    .value("Crc32Wrong"            , g::EventStatus::Crc32Wrong)
    .value("TailWrong"             , g::EventStatus::TailWrong) 
    .value("ChannelIDWrong"        , g::EventStatus::ChannelIDWrong)
    .value("CellSyncErrors"        , g::EventStatus::CellSyncErrors) 
    .value("ChnSyncErrors"         , g::EventStatus::ChnSyncErrors)
    .value("CellAndChnSyncErrors"  , g::EventStatus::CellAndChnSyncErrors)
    .value("AnyDataMangling"       , g::EventStatus::AnyDataMangling)
    .value("IncompleteReadout"     , g::EventStatus::IncompleteReadout)
    .value("IncompatibleData"      , g::EventStatus::IncompatibleData)
    .value("EventTimeOut"          , g::EventStatus::EventTimeOut) 
    .value("GoodNoCRCOrErrBitCheck", g::EventStatus::GoodNoCRCOrErrBitCheck) 
    .value("GoodNoCRCCheck"        , g::EventStatus::GoodNoCRCCheck) 
    .value("GoodNoErrBitCheck"     , g::EventStatus::GoodNoErrBitCheck) 
    .value("Perfect"               , g::EventStatus::Perfect); 
  
nb::enum_<g::ProtocolVersion>(m, "ProtocolVersion") 
    .value("Unknown"           , g::ProtocolVersion::Unknown)
    .value("V1"                , g::ProtocolVersion::V1)
    .value("V2"                , g::ProtocolVersion::V2)
    .value("V3"                , g::ProtocolVersion::V3); 

  // packets 
  nb::enum_<PacketType>(m, "TofPacketType")
    .value("Unknown"            , PacketType::Unknown            )
    .value("Command"            , PacketType::Command            )
    .value("RBEvent"            , PacketType::RBEvent            )
    .value("TofEventDeprecated" , PacketType::TofEventDeprecated )
    .value("TofEvent"           , PacketType::TofEvent           )
    .value("RBWaveform"         , PacketType::RBWaveform         )
    .value("HeartBeat"          , PacketType::HeartBeat          )
    .value("MasterTrigger"      , PacketType::MasterTrigger      )
    .value("RBHeader"           , PacketType::RBHeader           )
    .value("CPUMoniData"        , PacketType::CPUMoniData        )
    .value("MTBMoni"            , PacketType::MTBMoni            )
    .value("RBMoni"             , PacketType::RBMoni             )
    .value("PBMoniData"         , PacketType::PBMoniData         ) 
    .value("LTBMoniData"        , PacketType::LTBMoniData        )
    .value("PAMoniData"         , PacketType::PAMoniData         ) 
    .value("RBEventPayload"     , PacketType::RBEventPayload     )
    .value("RBEventMemoryView"  , PacketType::RBEventMemoryView  )
    .value("RBCalibration"      , PacketType::RBCalibration      );
  
  nb::enum_<g::LTBThreshold>(m, "LTBThreshold")
    .value("NoHit"   , g::LTBThreshold::NoHit)
    .value("Hit"     , g::LTBThreshold::Hit)
    .value("Beta"    , g::LTBThreshold::Beta)
    .value("Veto"    , g::LTBThreshold::Veto) 
    .value("Unknown" , g::LTBThreshold::Unknown);

  nb::class_<TofPacket>(m, "TofPacket")
    .def(nb::init<>())
    .def_static("from_bytestream", &TofPacket::from_bytestream)
    .def_prop_ro("packet_type", [](const TofPacket &p) {
       return p.packet_type;
    });

  // io 
  m.def("list_path_contents_sorted", &gondola::list_path_contents_sorted);
  
  nb::class_<g::TofPacketReader>(m, "TofPacketReader")
    .def(nb::init<std::string>())
    //.def("rewind", &Gaps::TofPacketReader::rewind)
    .def("get_next_packet", [](g::TofPacketReader &r) {
      return r.get_next_packet().unwrap();
    })
    .def_prop_ro("filename", &g::TofPacketReader::get_filename);

  //#ifdef BUILD_CXX_WITH_ROOT
  m.def("read_sd_legacy_example",&g::read_sd_legacy_example); 
  nb::class_<g::SDRootReader>(m, "SDRootReader")
    .def(nb::init<std::string, bool>(), 
           "file_name"_a,     // Required positional argument
           nb::kw_only(),     // Everything after this must be a keyword argument
           "mc"_a = false)     // Required keyword-only argument
    //.def(nb::init<std::string>())
    //.def("get_next_event", [](g::TofPacketReader &r) {
    //  return r.get_next_packet().unwrap();
    //})
    .def_ro("filename", &g::SDRootReader::filename)
    .def("get_event",      &g::SDRootReader::get_event)
    .def_ro("nevents_total", &g::SDRootReader::nevents_total)
    //.def("get_primary", &g::SDRootReader::get_primary)
    .def("get_primary", [](g::SDRootReader &r, u64 idx) -> nb::object {
      auto prim = r.get_primary(idx);
      if (prim.is_none()) {
        return nb::none();
      } else {
        g::Tracklet prim_value = prim.unwrap();
        return nb::cast(prim_value);
      }
    })
    .def("get_event_tof_energies"  , &g::SDRootReader::get_event_tof_energies)
    .def("get_simple_beta"         , &g::SDRootReader::get_simple_beta)
    .def("get_mc_tracks_edeps"     , &g::SDRootReader::get_mc_tracks_edeps) 
    .def("get_mc_tracks_edeps_trk" , &g::SDRootReader::get_mc_tracks_edeps_trk) 
    .def("get_mc_tracks_edeps_tof" , &g::SDRootReader::get_mc_tracks_edeps_tof) 
    .def("get_event_trk_energies"  , &g::SDRootReader::get_event_trk_energies);

  nb::class_<g::SDRootWriter>(m, "SDRootWriter")
    .def(nb::init<std::string, std::string, std::string, bool>(),
         nb::arg("fname"), nb::arg("geo_file") = "",
         nb::arg("file_mode") = "RECREATE", nb::arg("write_sim") = false)
    .def_ro("filename",      &g::SDRootWriter::filename)
    .def("add_event",        &g::SDRootWriter::add_event)
    .def("add_mc_event",     &g::SDRootWriter::add_mc_event,
         "Convert a McEvent to CEventMc and write it to the TreeMc (requires write_sim)")
    .def("write_sdpar",      &g::SDRootWriter::write_sdpar)
    .def("add_sim_primary",  &g::SDRootWriter::add_sim_primary,
         nb::arg("event"), nb::arg("triggered"),
         "Fill the primary into the generated (and triggered) histograms of the SimulationParameter tree")
    .def("set_generator",    &g::SDRootWriter::set_generator,
         nb::arg("uniform_beta"), nb::arg("beta_low"), nb::arg("beta_high"),
         nb::arg("uniform_log_e"), nb::arg("log_e_low"), nb::arg("log_e_high"),
         nb::arg("isotropic"), nb::arg("up_down_all"), nb::arg("limit"), nb::arg("pdg"),
         nb::arg("use_trigger"), nb::arg("use_digitizer"),
         nb::arg("g4_version") = "", nb::arg("physics_list") = "",
         "Primary generator and simulation settings, in crane's conventions (limit: half length of the cube in cm)")
    .def_ro("nevents_total", &g::SDRootWriter::nevents_total);
  //#endif 
  
  // caraspace
  nb::enum_<g::CRFrameObjectType>(m, "CRFrameObjectType")
     .value("Unknown",         g::CRFrameObjectType::Unknown)
     .value("TofPacket",       g::CRFrameObjectType::TofPacket)
     .value("TelemetryPacket", g::CRFrameObjectType::TelemetryPacket)
     .value("McTree",          g::CRFrameObjectType::McTree)
     .value("CRFrameHeader",   g::CRFrameObjectType::CRFrameHeader)
     .value("CRFileSummary",   g::CRFrameObjectType::CRFileSummary); 

  nb::enum_<g::GapsDataSource>(m, "GapsDataSource")
     .value("Unknown",   g::GapsDataSource::Unknown)
     .value("GCU",       g::GapsDataSource::GCU)
     .value("AUXGCU",    g::GapsDataSource::AUXGCU)
     .value("TOFCPU",    g::GapsDataSource::TOFCPU)
     .value("TELEMETRY", g::GapsDataSource::TELEMETRY);

  nb::enum_<g::CRFrameType>(m, "CRFrameType")
     .value("Unknown",        g::CRFrameType::Unknown)
     .value("RunInfo",        g::CRFrameType::RunInfo)
     .value("Geometry",       g::CRFrameType::Geometry)
     .value("Calibration",    g::CRFrameType::Calibration)
     .value("DetectorStatus", g::CRFrameType::DetectorStatus)
     .value("Monitoring",     g::CRFrameType::Monitoring)
     .value("Physics",        g::CRFrameType::Physics);

  nb::class_<g::CRFrameHeader>(m, "CRFrameHeader")
    .def(nb::init<>())
    .def_rw("version"         , &g::CRFrameHeader::version)
    .def_rw("is_event"        , &g::CRFrameHeader::is_event)
    .def_rw("run_id"          , &g::CRFrameHeader::run_id)
    .def_rw("event_id"        , &g::CRFrameHeader::event_id)
    .def_rw("frame_id"        , &g::CRFrameHeader::frame_id)
    .def_rw("frame_type"      , &g::CRFrameHeader::frame_type)
    .def_ro("data_sources"    , &g::CRFrameHeader::data_sources)
    .def("add_datasource"     , &g::CRFrameHeader::add_datasource)
    .def("__repr__"           , &g::CRFrameHeader::to_string);

  nb::class_<g::CRFileSummary>(m, "CRFileSummary")
    .def(nb::init<>())
    .def_ro("version"         , &g::CRFileSummary::version)
    .def_ro("run_id"          , &g::CRFileSummary::run_id)
    .def_ro("subrun"          , &g::CRFileSummary::subrun)
    .def_ro("n_frames"        , &g::CRFileSummary::n_frames)
    .def_ro("min_evid"        , &g::CRFileSummary::min_evid)
    .def_ro("max_evid"        , &g::CRFileSummary::max_evid)
    .def_ro("first_gcutime"   , &g::CRFileSummary::first_gcutime)
    .def_ro("last_gcutime"    , &g::CRFileSummary::last_gcutime)
    .def_ro("first_gpstime"   , &g::CRFileSummary::first_gpstime)
    .def_ro("last_gpstime"    , &g::CRFileSummary::last_gpstime)
    .def_ro("data_sources"    , &g::CRFileSummary::data_sources)
    .def_ro("missing_evid"    , &g::CRFileSummary::missing_evid)
    .def_ro("footer_len"      , &g::CRFileSummary::footer_len)
    .def_prop_ro("n_missing"  , &g::CRFileSummary::n_missing)
    .def("__repr__"           , &g::CRFileSummary::to_string);

  nb::class_<g::CRFrameObject>(m, "CRFrameObject")
     .def("to_bytestream", &g::CRFrameObject::to_bytestream); 

  nb::class_<g::CRReader>(m, "CRReader")
    .def(nb::init<std::string>())
    .def("get_next_frame", &g::CRReader::get_next_frame) 
    .def_prop_ro("filenames", &g::CRReader::get_filenames)
    // None for files without a footer
    .def_prop_ro("summaries", [](const g::CRReader &self) {
      Vec<std::optional<g::CRFileSummary>> summaries;
      for (auto const &s : self.get_summaries()) {
        summaries.push_back(s);
      }
      return summaries;
    })
    .def_prop_ro("current_summary", [](const g::CRReader &self) -> std::optional<g::CRFileSummary> {
      return self.get_current_summary();
    });
  
  nb::class_<g::CRFrame>(m, "CRFrame") 
    .def(nb::init<>())  
    .def("get_tofpacket", [](g::CRFrame &f, const std::string &name) {
      return f.get_tofpacket(name).unwrap();
    })
    .def("has"             , &g::CRFrame::has)
    .def_prop_ro("header"  , [](const g::CRFrame &f) -> std::optional<g::CRFrameHeader> {
      return f.get_header();
    })
    .def("put_header"      , &g::CRFrame::put_header)
    .def("add_datasource"  , &g::CRFrame::add_datasource)
    .def_prop_ro("is_empty_event", &g::CRFrame::is_empty_event)
    .def("to_string", &g::CRFrame::to_string);

  // events  
  nb::class_<g::TofHit>(m, "TofHit")
    .def(nb::init<>())
    .def_ro("version"        , &g::TofHit::version)
    //.def_prop_ro("time_a"    , &g::TofHit::get_time_a)
    //.def_prop_ro("time_b"    , &g::TofHit::get_time_b)
    //.def_prop_ro("charge_a"  , &g::TofHit::get_charge_a)
    //.def_prop_ro("charge_b"  , &g::TofHit::get_charge_b)
    //.def_prop_ro("peak_a"    , &g::TofHit::get_peak_a)
    //.def_prop_ro("peak_b"    , &g::TofHit::get_peak_b)
    .def_rw("time_a"         , &g::TofHit::time_a_f32)
    .def_rw("time_b"         , &g::TofHit::time_b_f32)
    .def_rw("charge_a"       , &g::TofHit::charge_a_f32)
    .def_rw("charge_b"       , &g::TofHit::charge_b_f32)
    .def_rw("peak_a"         , &g::TofHit::peak_a_f32)
    .def_rw("peak_b"         , &g::TofHit::peak_b_f32)
    .def_rw("edep_corrected" , &g::TofHit::edep_corrected)
    .def_prop_ro("edep"             , &g::TofHit::get_edep)
    .def_prop_ro("edep_noatt"       , &g::TofHit::get_edep_noatt)
    .def_prop_ro("edep_linear"      , &g::TofHit::get_edep_linear)
    .def_prop_ro("edep_linear_noatt", &g::TofHit::get_edep_linear_noatt)
    .def_prop_ro("x0"        , &g::TofHit::get_x_pos)
    .def_prop_ro("t0_uncorr" , &g::TofHit::get_t0_relative)
    .def_prop_ro("obeys_causality", &g::TofHit::obeys_causality)
    // writable, so the L1 into  ROOT
    .def_rw("tot_low_a"      , &g::TofHit::tot_low_a)
    .def_rw("tot_low_b"      , &g::TofHit::tot_low_b)
    .def_rw("tot_high_a"     , &g::TofHit::tot_high_a)
    .def_rw("tot_high_b"     , &g::TofHit::tot_high_b)
    .def_rw("slp_low_a"      , &g::TofHit::tot_slp_low_a)
    .def_rw("slp_low_b"      , &g::TofHit::tot_slp_low_b)
    .def_rw("slp_high_a"     , &g::TofHit::tot_slp_high_a)
    .def_rw("slp_high_b"     , &g::TofHit::tot_slp_high_b)
    .def_rw("baseline_a"     , &g::TofHit::baseline_a)
    .def_rw("baseline_a_rms" , &g::TofHit::baseline_a_rms)
    .def_rw("baseline_b"     , &g::TofHit::baseline_b)
    .def_rw("baseline_b_rms" , &g::TofHit::baseline_b_rms)
    .def_rw("paddle_len"     , &g::TofHit::paddle_len)
    .def_rw("event_t0"       , &g::TofHit::event_t0)
    .def_rw("paddle_id"      , &g::TofHit::paddle_id)
    .def("to_string"         , &g::TofHit::to_string)
    .def("__repr__", [](g::TofHit &h) {
      return "<NBWrapper" + h.to_string() + ">";
    }); 
  
  //nb::class_<g::TofEvent>(m, "TofEvent")
  //  .def(nb::init<>())
  //  .def_static("from_tofpacket", &g::TofEvent::from_tofpacket) 
  //  .def_ro("dsi_j_mask"        , &g::TofEvent::dsi_j_mask)
  //  .def("normalize_hit_times"  , &g::TofEvent::normalize_hit_times)
  //  .def_prop_ro("hits"         , &g::TofEvent::get_hits)
  //  .def_prop_ro("rb_ids"       , &g::TofEvent::get_rbids)
  //  .def_prop_ro("timestamp48"  , &g::TofEvent::get_timestamp48)
  //  .def_prop_ro("rb_link_ids"  , &g::TofEvent::get_rb_link_ids) 
  //  .def_prop_ro("trigger_hits" , &g::TofEvent::get_trigger_hits) 
  //  .def_prop_ro("trigger_sources", &g::TofEvent::get_trigger_sources)
  //  .def("to_string"            , &g::TofEvent::to_string);
  
  nb::class_<g::TofEvent>(m, "TofEvent")
    .def(nb::init<>())
    .def_static("from_tofpacket"   , &g::TofEvent::from_tofpacket) 
    .def_rw("event_id"             , &g::TofEvent::event_id)
    .def_rw("run_id"               , &g::TofEvent::run_id)
    .def_rw("dsi_j_mask"           , &g::TofEvent::dsi_j_mask)
    .def_rw("channel_masks"        , &g::TofEvent::channel_mask)
    .def_rw("status"               , &g::TofEvent::status)
    .def("set_event_status"        , &g::TofEvent::set_event_status)
    .def("get_event_status"        , &g::TofEvent::get_event_status)
    .def("set_timestamp48"         , &g::TofEvent::set_timestamp48)
    //.def("normalize_hit_times"  , &g::TofEvent::normalize_hit_times)
    //.def_prop_ro("hits"         , &g::TofEvent::get_hits)
    .def_rw("hits"                 , &g::TofEvent::hits)
    .def("move_hits"               , &g::TofEvent::move_hits)
    .def("strip_rbevents"          , &g::TofEvent::strip_rbevents)
    .def_prop_ro("timestamp48"     , &g::TofEvent::get_timestamp48)
    .def_prop_ro("rb_link_ids"     , &g::TofEvent::get_rb_link_ids) 
    //.def_prop_ro("trigger_hits"   , &g::TofEventSummary::get_trigger_hits) 
    .def_prop_ro("trigger_pids"    , &g::TofEvent::get_trigger_pids)
    .def_prop_ro("trigger_hits"    , [](g::TofEvent &self) {
      auto thits        = self.get_trigger_hits();
      Vec<Vec<int>> thits_py = {};
      for (auto const &h : thits) {
        Vec<int> h_py    = {};
        h_py.push_back((int)std::get<0>(h));
        h_py.push_back((int)std::get<1>(h));
        h_py.push_back((int)std::get<2>(h));
        h_py.push_back((int)std::get<3>(h));
        thits_py.push_back(h_py);
      } 
      return thits_py;
    })
    .def_prop_ro("trigger_sources" , &g::TofEvent::get_trigger_sources)
    .def_rw("trigger_sources_bytes", &g::TofEvent::trigger_sources)
    .def("to_string"               , &g::TofEvent::to_string);

  //---------------------------------------------------------
  // Telemetry packets & reader
  nb::enum_<g::TelemetryPacketType>(m, "TelemetryPacketType")
    .value("Unknown"           , g::TelemetryPacketType::Unknown            )
    .value("CardHKP"           , g::TelemetryPacketType::CardHKP            )
    .value("CoolingHK"         , g::TelemetryPacketType::CoolingHK          )
    .value("PDUHK"             , g::TelemetryPacketType::PDUHK              )
    .value("Tracker"           , g::TelemetryPacketType::Tracker            )
    .value("TrackerDAQCntr"    , g::TelemetryPacketType::TrackerDAQCntr     )
    .value("GPS"               , g::TelemetryPacketType::GPS                )
    .value("TrkTempLeak"       , g::TelemetryPacketType::TrkTempLeak        )
    .value("BoringEvent"       , g::TelemetryPacketType::BoringEvent        )
    .value("RBWaveform"        , g::TelemetryPacketType::RBWaveform         )
    .value("AnyTofHK"          , g::TelemetryPacketType::AnyTofHK           )
    .value("GcuEvtBldSettings" , g::TelemetryPacketType::GcuEvtBldSettings  )
    .value("LabJackHK"         , g::TelemetryPacketType::LabJackHK          )
    .value("MagHK"             , g::TelemetryPacketType::MagHK              )
    .value("GcuMon"            , g::TelemetryPacketType::GcuMon             )
    .value("InterestingEvent"  , g::TelemetryPacketType::InterestingEvent   )
    .value("NoGapsTriggerEvent", g::TelemetryPacketType::NoGapsTriggerEvent )
    .value("NoTofDataEvent"    , g::TelemetryPacketType::NoTofDataEvent     )
    .value("Ack"               , g::TelemetryPacketType::Ack                )     
    .value("TmP33"             , g::TelemetryPacketType::TmP33              )
    .value("TmP34"             , g::TelemetryPacketType::TmP34              )
    .value("TmP37"             , g::TelemetryPacketType::TmP37              )
    .value("TmP38"             , g::TelemetryPacketType::TmP38              )
    .value("TmP55"             , g::TelemetryPacketType::TmP55              )
    .value("TmP64"             , g::TelemetryPacketType::TmP64              )
    .value("TmP96"             , g::TelemetryPacketType::TmP96              )
    .value("TmP214"            , g::TelemetryPacketType::TmP214             )
    .value("HeatHVLVSettings"  , g::TelemetryPacketType::HeatHVLVSettings   )
    .value("LabJackSettings"   , g::TelemetryPacketType::LabjackSettings    )
    .value("SurvivalPacket"    , g::TelemetryPacketType::SurvivalPacket     )
    .value("GcuMonHKAddendum"  , g::TelemetryPacketType::GcuMonHKAddendum   )
    .value("TeleMainSettings"  , g::TelemetryPacketType::TeleMainSettings   )
    .value("PacketStats"       , g::TelemetryPacketType::PacketStats        )
    .value("DecimationSettings", g::TelemetryPacketType::DecimationSettings )
    .value("RPiHKP"            , g::TelemetryPacketType::RPiHKP             )
    .value("GcuEvtBuilderStats", g::TelemetryPacketType::GcuEvtBuilderStats )
    .value("SipGpsPosition"    , g::TelemetryPacketType::SipGpsPosition     )
    .value("SipGpsTime"        , g::TelemetryPacketType::SipGpsTime         )
    .value("SipPressure"       , g::TelemetryPacketType::SipPressure        )
    .value("RatePacket"        , g::TelemetryPacketType::RatePacket         )
    .value("AnyTrackerHK"      , g::TelemetryPacketType::AnyTrackerHK       );
  
  nb::class_<g::TelemetryPacketHeader>(m, "TelemetryPacketHeader")
    .def(nb::init<>())
    .def_prop_ro("gcutime" , &g::TelemetryPacketHeader::get_gcutime)
    .def_ro("packet_type"  , &g::TelemetryPacketHeader::ptype)
    .def_ro("counter"      , &g::TelemetryPacketHeader::counter)
    .def_ro("length"       , &g::TelemetryPacketHeader::length)
    .def_ro("checksum"     , &g::TelemetryPacketHeader::checksum)
    .def("to_string"       , &g::TelemetryPacketHeader::to_string)
    .def("__str__", [](const g::TelemetryPacketHeader& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TelemetryPacketHeader& self) {
        return nb::str("{}").format(self.to_string());
    });

  nb::class_<g::TelemetryPacket>(m, "TelemetryPacket")
    .def(nb::init<>())
    .def_ro("header"          , &g::TelemetryPacket::header)
    .def_ro("payload"         , &g::TelemetryPacket::payload)
    .def_prop_ro("is_event_packet" , &g::TelemetryPacket::is_event_packet)
    .def("get_paddle_len"     , [](const g::TelemetryPacket& self, u8 pid) {
      auto paddle = self.paddles->at(pid);
      return paddle.length;
    })
    .def("from_bytestream"    , &g::TelemetryPacket::from_bytestream)
    .def("to_string"          , &g::TelemetryPacket::to_string)
    .def("__str__", [](const g::TelemetryPacket& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TelemetryPacket& self) {
        return nb::str("{}").format(self.to_string());
    });

  nb::class_<g::TrkHeader>(m, "TrkHeader")
    .def(nb::init<>())
    .def_static("from_bytestream", &g::TrkHeader::from_bytestream)
    .def("__str__", [](const g::TrkHeader& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TrkHeader& self) {
        return nb::str("{}").format(self.to_string());
    });
  
  nb::class_<g::TrkHit>(m, "TrkHit")
    .def(nb::init<>())
    .def_rw("layer"           , &g::TrkHit::layer)
    .def_rw("row"             , &g::TrkHit::row)
    .def_rw("module"          , &g::TrkHit::module)
    .def_rw("channel"         , &g::TrkHit::channel)
    .def_rw("adc"             , &g::TrkHit::adc)
    .def_rw("oscillator"      , &g::TrkHit::oscillator)
    .def_rw("energy"          , &g::TrkHit::energy)
    .def_rw("asic_event_code" , &g::TrkHit::asic_event_code)
    
    .def("__str__", [](const g::TrkHit& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TrkHit& self) {
        return nb::str("{}").format(self.to_string());
    });

  nb::class_<g::TrkEvent>(m, "TrkEvent")
    .def(nb::init<>())
    .def_ro("hits"      , &g::TrkEvent::hits)
    .def("__str__", [](const g::TrkEvent& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TrkEvent& self) {
        return nb::str("{}").format(self.to_string());
    });

  nb::class_<g::TrkEventPacket>(m, "TrkEventPacket")
    .def(nb::init<>())
    .def_ro("events"      , &g::TrkEventPacket::events)
    .def_static("from_bytestream", [](Vec<u8> stream, usize pos) {
        return g::TrkEventPacket::from_bytestream(stream, pos).unwrap();
    })    
    .def("__str__", [](const g::TrkEventPacket& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TrkEventPacket& self) {
        return nb::str("{}").format(self.to_string());
    });

  nb::class_<g::TelemetryPacketReader>(m, "TelemetryPacketReader")
    .def(nb::init<std::string>())
    .def_prop_ro("filenames"         , &g::TelemetryPacketReader::get_filenames)
    .def("get_next_packet"           , &g::TelemetryPacketReader::get_next_packet)
    .def_prop_ro("exhausted"         , &g::TelemetryPacketReader::is_exhausted)
    .def_prop_ro("get_packet_index"  , &g::TelemetryPacketReader::get_packet_index)
    .def("print_packet_index"        , &g::TelemetryPacketReader::print_packet_index)
    .def("cache_all_packets"         , &g::TelemetryPacketReader::cache_all_packets)
    .def("count_packets"             , &g::TelemetryPacketReader::count_packets)
    .def("get_paddle_len"     , [](const g::TelemetryPacketReader& self, u8 pid) {
      auto paddle = self.paddles->at(pid);
      return paddle.length;
    })
    .def("rewind"                    , &g::TelemetryPacketReader::rewind);
  
  nb::class_<g::TelemetryEvent>(m, "TelemetryEvent")
    .def(nb::init<>())
    .def_static("from_telemetrypacket", [](g::TelemetryPacket &pack) {
      auto data = g::TelemetryEvent::from_telemetrypacket(pack);
      if (data.is_ok()) {
        return data.unwrap();
      }  
      throw nb::value_error("Error when unpacking TelemetryEvent!");
    })
    .def_static("from_bytestream", [](Vec<u8> stream, usize pos) {
      auto data = g::TelemetryEvent::from_bytestream(stream, pos);
      if (data.is_ok()) {
        return data.unwrap();
      }  
      throw nb::value_error("Error when unpacking TelemetryEvent!");
      //return g::TelemetryEvent::from_bytestream(stream, pos).unwrap();
    })
    .def_rw("event_id"           , &g::TelemetryEvent::event_id)
    .def_rw("tof"                , &g::TelemetryEvent::tof_event)
    .def_rw("tracker"            , &g::TelemetryEvent::trk_hits)
    .def("__str__", [](const g::TelemetryEvent& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::TelemetryEvent& self) {
        return nb::str("{}").format(self.to_string());
    });

  // Spike cleaning functions
  m.def("spike_cleaning_drs4", &g::spike_cleaning_drs4, 
        nb::arg("wf"), nb::arg("tCell"), nb::arg("spikes"),
        "Original DRS4 spike cleaning from the DRS4 manual");
  
  m.def("spike_cleaning_simple", &g::spike_cleaning_simple, 
        nb::arg("voltages"), nb::arg("calibrated") = true,
        "Simpler spike cleaning version (by Jamie)");
  
  m.def("spike_cleaning_all", &g::spike_cleaning_all, 
        nb::arg("voltages"), nb::arg("calibrated") = true,
        "Jamie's simpler version with single-width spike correction");
  
  // physics part 
  nb::class_<g::RecoHit>(m, "RecoHit")
    .def(nb::init<>())
    .def_ro("x"                  , &g::RecoHit::x) 
    .def_ro("x_err"              , &g::RecoHit::x_err) 
    .def_ro("y"                  , &g::RecoHit::y) 
    .def_ro("y_err"              , &g::RecoHit::y_err) 
    .def_ro("z"                  , &g::RecoHit::z) 
    .def_ro("z_err"              , &g::RecoHit::z_err) 
    .def_ro("time"               , &g::RecoHit::time) 
    .def_ro("energy"             , &g::RecoHit::energy) 
    .def_ro("volume"             , &g::RecoHit::volume) 
    .def("__str__", [](const g::RecoHit& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::RecoHit& self) {
        return nb::str("{}").format(self.to_string());
    });
  
  // --------------------------------------------------
    
  nb::class_<g::McEvent>(m, "McEvent")
    .def(nb::init<>())
    .def_static("from_bytestream", [](nb::bytes stream) {
        auto data = Vec<u8>((const u8*)stream.c_str(),
                            (const u8*)stream.c_str() + stream.size());
        usize pos = 0;
        auto ev   = g::McEvent::from_bytestream(data, pos);
        if (ev.is_err()) {
          throw nb::value_error(("Error when unpacking McEvent! " + ev.unwrap_err().reason).c_str());
        }
        return ev.unwrap();
      }, nb::arg("stream"),
      "Deserialize a McEvent, e.g. from the payload of a caraspace frame object")
    .def_ro("run_id"             , &g::McEvent::run_id)
    .def_ro("event_id"           , &g::McEvent::event_id)
    .def_ro("primary"            , &g::McEvent::primary)
    .def_prop_ro("nhits"         , [](const g::McEvent &ev) {
      return ev.hits.size();
    });
  
  // --------------------------------------------------
    
  nb::class_<g::Tracklet>(m, "Tracklet")
    .def(nb::init<std::shared_ptr<g::RecoHit>>())
    .def_ro("is_infinite"        , &g::Tracklet::is_infinite) 
    .def_ro("pdg"                , &g::Tracklet::pdg) 
    .def_ro("beta"               , &g::Tracklet::beta) 
    .def_ro("beta_err"           , &g::Tracklet::beta_err) 
    .def_prop_ro("edeps"         , [] (const g::Tracklet &t) {
      auto ed = Vec<f32>();
      for (auto const &k: t.edeps) {
        ed.push_back(std::get<1>(k));
      }     
      return ed;     
    })
    .def_prop_ro("vids"         , [] (const g::Tracklet &t) {
      auto v = Vec<f32>();
      for (auto const &k: t.edeps) {
        v.push_back(std::get<0>(k));
      }     
      return v;     
    })
    .def_ro("coldens"            , &g::Tracklet::coldens)
    .def_prop_ro("vertex"        , &g::Tracklet::get_vertex) 
    .def_prop_ro("stop"          , &g::Tracklet::get_stop) 
    .def_prop_ro("stop_raw"      , &g::Tracklet::get_stop_raw) 
    .def_prop_ro("vertex_mom", [](const g::Tracklet &t) {
       return get_coordinates(t.vertex_mom_x, t.vertex_mom_y, t.vertex_mom_z);
    })
    .def_prop_ro("gof", [](const g::Tracklet &t) -> nb::object {
      if (t.gof.is_none()) {
        return nb::none();
      } else {
        //return (f32)t.gof.unwrap();
        auto gof_ = t.gof;
        f32 gof_value = gof_.unwrap();
        return nb::cast(gof_value);
      }
    })
  
    .def("__str__", [](const g::Tracklet& self) {
        return nb::str("{}").format(self.to_string());
    })
    .def("__repr__", [](const g::Tracklet& self) {
        return nb::str("{}").format(self.to_string());
    });

}


