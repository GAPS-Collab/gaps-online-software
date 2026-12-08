// This file is part of gaps-online-software and published 
// under the GPLv3 license

#include<numeric>
#include<sstream>
#include<format>
#include<limits>
#include<bitset>
#include<cmath>
#include <array>
#include <sstream>
#include <numbers>
#include <algorithm>
#include <bit>
#include <iterator>

#include "events.h"
#include "io/parsers.h"
#include "serialization.h"
#include "version.h"

#include "spdlog/spdlog.h"
#include "spdlog/cfg/env.h"

namespace g = gondola;
using namespace result;

/// masks to decode LTB hit masks
const u16 LTB_CH0 = 0x3   ;
const u16 LTB_CH1 = 0xc   ;
const u16 LTB_CH2 = 0x30  ; 
const u16 LTB_CH3 = 0xc0  ;
const u16 LTB_CH4 = 0x300 ;
const u16 LTB_CH5 = 0xc00 ;
const u16 LTB_CH6 = 0x3000;
const u16 LTB_CH7 = 0xc000;
const u16 LTB_CHANNELS[8] = {
    LTB_CH0,
    LTB_CH1,
    LTB_CH2,
    LTB_CH3,
    LTB_CH4,
    LTB_CH5,
    LTB_CH6,
    LTB_CH7
};

const Vec<Vec<u8>> PHYSICAL_CHANNELS = {
  {1,2},
  {3,4},
  {5,6},
  {7,8},
  {9,10},
  {11,12},
  {13,14},
  {15,16}
};


/**********************************************************/

namespace gondola {

  auto mt_event_get_timestamp_abs48(u64 mtb_timestamp, u64 gps_timestamp, u64 tiu_timestamp) -> u64 {
    u64 gps       = gps_timestamp;
    u64 timestamp = mtb_timestamp;
    if (timestamp < tiu_timestamp){
      // it has wrapped
      timestamp += std::numeric_limits<u32>::max() + 1;
    }
    u64 hundred_m = 100000000;
    u64 gps_mult = hundred_m*gps;
    u64 ts = gps_mult + (timestamp - (u64)tiu_timestamp);
    return ts;
  }
  
  std::ostream& operator<<(std::ostream& os, const g::EventQuality& qual) {
    os << "<EventQuality: " ;
    switch (qual) {
      case g::EventQuality::Unknown : { 
        os << "Unknown>";
        break;
      }
      case g::EventQuality::Silver : { 
        os << "Silver>";
        break;
      }
      case g::EventQuality::Gold : { 
        os << "Gold>";
        break;
      }
      case g::EventQuality::Diamond : { 
        os << "Diamond>";
        break;
      }
      case g::EventQuality::FourLeafClover : {
        os << "FourLeafClover>";
        break;
      }
    }
    return os;
  }

  /**********************************************************/

  std::ostream& operator<<(std::ostream& os, const g::HitQuality& quality) {
    os << "<HitQuality: " ;
    switch (quality) {
      case g::HitQuality::Unknown : {
        os << "Unknown>";
        break;
      }
      case g::HitQuality::Mangled : {
        os << "Mangled>";
        break;
      }
      case g::HitQuality::MissingHit : {
        os << "MissingHit>";
        break;
      }
      case g::HitQuality::LowPedPlusPedRMS : {
        os << "LowPedPlusPedRMS>";
        break;
      }
      case g::HitQuality::LowRMSgrThree : {
        os << "LowRMSgrThree>";
        break;
      }
      case g::HitQuality::LowElenaCuts : {
        os << "LowElenaCuts>";
        break;
      }
      case g::HitQuality::Low : {
        os << "Low>";
        break;
      }
      case g::HitQuality::MidPedRMS : {
        os << "MidPedRMS>";
        break;
      }
      case g::HitQuality::MidPos : {
        os << "MidPos>";
        break;
      }
      case g::HitQuality::MidPedRMSandPos : {
        os << "MidPedRMSandPos>";
        break;
      }
      case g::HitQuality::MidPosSat : {
        os << "MidPosSat>";
        break;
      }
      case g::HitQuality::MidPosSatReprocess : {
        os << "MidPosSatReprocess>";
        break;
      }
      case g::HitQuality::MidPosReprocess : {
        os << "MidPosReprocess>";
        break;
      }
      case g::HitQuality::Mid : {
        os << "Mid>";
        break;
      }
      case g::HitQuality::HighSat : {
        os << "HighSat>";
        break;
      }
      case g::HitQuality::High : {
        os << "High>";
        break;
      }
      case g::HitQuality::ReprocessHigh : {
        os << "ReprocessHigh>";
        break;
      }
      case g::HitQuality::ReprocessHighSat : {
        os << "ReprocessHighSat>";
        break;
      }
    }
    return os;
  }

  /**********************************************************/

  // Domains derived from the "side rms vs peak" study (40h dataset):
  //  * rms <  RMS_GOOD_MAX                       -> unconditionally good (High)
  //  * rms >= RMS_LOW_MIN                         -> unconditionally bad  (Low), any peak
  //  * RMS_GOOD_MAX <= rms < RMS_LOW_MIN          -> "correctable" triangle: a large
  //    peak (good S/N) can still compensate for the elevated baseline noise. The
  //    triangle's hypotenuse runs from (RMS_GOOD_MAX, peak=0) to (RMS_LOW_MIN, PEAK_REF),
  //    so hits on/right of it (low peak relative to rms) are Mid, the rest stay High.
  constexpr f32 RMS_GOOD_MAX = 1.8f;
  constexpr f32 RMS_LOW_MIN  = 3.0f;
  constexpr f32 PEAK_REF     = 600.0f;
  constexpr f32 PED_REF_JEFF     = 1.0f;
  constexpr f32 PEDRMS_REF_JEFF     = 2.0f;


  constexpr f32 RMS_REPROCESS_MIN = 1.7f;

  // Placeholder
  constexpr f32 POS_CUT_LENGTH_MM = 100.0f;

  std::ostream& operator<<(std::ostream& os, const g::TofHit& th) {
    os << th.to_string();
    return os;
  }
  
  //std::ostream& operator<<(std::ostream& os, const g::MasterTriggerEvent& mt) {
  //  os << mt.to_string();
  //  return os;
  //}
  
  std::ostream& operator<<(std::ostream& os, const g::TofEvent& te) {
    os << te.to_string();
    return os;
  }
  
  std::ostream& operator<<(std::ostream& os, const g::RBEvent& re) {
    os << re.to_string();
    return os;
  }
  
  std::ostream& operator<<(std::ostream& os, const g::RBEventHeader& rh) {
    os << rh.to_string();
    return os;
  }
  
  std::ostream& operator<<(std::ostream& os, const g::RBWaveform& wf) {
    os << wf.to_string();
    return os;
  }
  
  
  std::ostream& operator<<(std::ostream& os, const g::CompressionLevel& level) {
     os << "<CompressionLevel: " ;
     switch (level) {
       case g::CompressionLevel::Unknown : { 
         os << "Unknown>";
         break;
       }
       case g::CompressionLevel::None : { 
         os << "None>";
         break;
       }
     }
     return os;
  }
  
  /**********************************************************/
  
  std::ostream& operator<<(std::ostream& os, const g::EventStatus& qual) {
     os << "<EventStatus: " ;
     switch (qual) {
       case g::EventStatus::Unknown : { 
         os << "Unknown>";
         break;
       }
       case g::EventStatus::Crc32Wrong : { 
         os << "Crc32Wrong>";
         break;
       }
       case g::EventStatus::TailWrong : { 
         os << "TailWrong>";
         break;
       }
       case g::EventStatus::IncompleteReadout : { 
         os << "IncompleteReadout>";
         break;
       }
       case g::EventStatus::Perfect : { 
         os << "Perfect>";
         break;
       }
       case g::EventStatus::ChannelIDWrong : { 
         os << "ChannelIDWrong>";
         break;
       }
       case g::EventStatus::CellSyncErrors : {
         os << "CellSyncErrors>";
         break;
       }
       case g::EventStatus::ChnSyncErrors  : {
         os << "ChnSyncErrors>";
         break;
       }
       case g::EventStatus::CellAndChnSyncErrors : {
         os << "CellAndChnSyncErrors>";
         break;
       }
       case g::EventStatus::AnyDataMangling : {
         os << "AnyDataMangling>";
         break;
       }
       case g::EventStatus::IncompatibleData : {
         os << "IncompleteData>";
         break;
       }
       case g::EventStatus::EventTimeOut   : {
         os << "EventTimeOut>";
         break;
       }
       case g::EventStatus::GoodNoCRCOrErrBitCheck : {
         os << "GoodNoCRCOrErrBitCheck>";
         break;
       }
       case g::EventStatus::GoodNoCRCCheck : {
         os << "GoodNoCRCCheck>";
         break;
       }
       case g::EventStatus::GoodNoErrBitCheck : {
         os << "GoodNoErrBitCheck>";
         break;
       }
     }
     return os;
  }
  
  /**********************************************************/
  
  std::ostream& operator<<(std::ostream& os, const g::TriggerType& t_type) {
     os << "<TriggerType: " ;
     switch (t_type) {
       case g::TriggerType::Unknown : { 
         os << "Unknown>";
         break;
       }
       case g::TriggerType::Gaps : { 
         os << "Gaps>";
         break;
       }
       case g::TriggerType::Any : { 
         os << "Any>";
         break;
       }
       case g::TriggerType::Track : { 
         os << "Track>";
         break;
       }
       case g::TriggerType::TrackCentral : { 
         os << "TrackCentral>";
         break;
       }
       case g::TriggerType::Poisson : { 
         os << "Poisson>";
         break;
       }
       case g::TriggerType::Forced : { 
         os << "Forced>";
         break;
       }
     }
     return os;
  }
  
  /**********************************************************/
  
  std::ostream& operator<<(std::ostream& os, const g::LTBThreshold& thresh) {
    os << "<LTBThresholde: " ;
    switch (thresh) {
      case g::LTBThreshold::Unknown : { 
        os << "Unknown>";
        break;
      }
      case g::LTBThreshold::NoHit : { 
        os << "NoHit>";
        break;
      }
      case g::LTBThreshold::Hit : { 
        os << "Hit>";
        break;
      }
      case g::LTBThreshold::Beta : { 
        os << "Beta>";
        break;
      }
      case g::LTBThreshold::Veto : { 
        os << "Veto>";
        break;
      }
    }
    return os;
  }
}

//classifies side behavior
auto g::classify_side(f32 rms, f32 peak, f32 ped, f32 tot725) -> g::HitQuality {

  // +++++  large pulse IFs +++++
  if ((tot725 != 0) && (rms > RMS_REPROCESS_MIN)) {
  
   return g::HitQuality::ReprocessHighSat;
  
  } else if (tot725 != 0) {
   return g::HitQuality::HighSat;
  }
  
  if ((peak > PEAK_REF) && (rms > RMS_REPROCESS_MIN)) {
   return g::HitQuality::ReprocessHigh;  
  } else if (peak > PEAK_REF) {
   return g::HitQuality::High;
  }
  // +++++  END large pulse IFs +++++
  
  f32 boundary = RMS_GOOD_MAX + (RMS_LOW_MIN - RMS_GOOD_MAX) * (peak / PEAK_REF);
  //mid and low side classificaiton
  if (rms >= RMS_LOW_MIN) { // box2 cuts
   return g::HitQuality::LowRMSgrThree;
  } else if ((rms >= PEDRMS_REF_JEFF) && (std::abs(ped) >= PED_REF_JEFF)) { // jeff's cuts
   return g::HitQuality::LowPedPlusPedRMS;
  }  
  if (rms >= boundary) { //coincidence (box1) cuts
   return g::HitQuality::MidPedRMS;
  }
  //anything else will be a good pulse...
  return g::HitQuality::High;
}


// NB: get_x_pos() is measured from end A (x=0) to end B (x=paddle_len_mm),
// not centered on the paddle - see get_edep()/sd_legacy.cxx for the same
// convention.
auto g::position_ok(const g::TofHit& hit) -> bool {
  f32 paddle_len_mm = 10.0f * hit.paddle_len;
  f32 x_pos_mm      = hit.get_x_pos(); // already mm
  return (x_pos_mm > POS_CUT_LENGTH_MM) && (x_pos_mm < paddle_len_mm - POS_CUT_LENGTH_MM);
}


/**********************************************************/

/// FIXME - this needs to go away as soon as we have the general
/// thing fixed
auto g::corrected_rms_noWF(f32 mu, f32 sigB, u32 num) -> f32 {
  f32 n   = static_cast<f32>(num);
  f32 val = ((n - mu*mu) / n) * (sigB*sigB) - mu*mu;
  if (!std::isfinite(val) || val < 0.0f) {
    return std::numeric_limits<f32>::quiet_NaN();
  }
  return std::sqrt(val);
}

auto g::classify_hit(const g::TofHit& hit) -> g::HitQuality {

  //fatal analysis cuts...
  //hit obeys causality
  if (!hit.obeys_causality()) {
    return g::HitQuality::Low;
  }
  // #### Elena's cuts - cases where the analysis itself failed ####
  if (hit.baseline_a == 0 || hit.get_time_a() == 0
   || hit.baseline_b == 0 || hit.get_time_b() == 0
   || hit.get_time_a() > 350 || hit.get_time_b() > 350) {
    return g::HitQuality::LowElenaCuts;
  }


  // #### ped RMS and Ped classificaiton... ####
  // (uncorrected) rms if the correction is undefined (NaN)
  f32 baseline_a_rms_correction = g::corrected_rms_noWF(hit.baseline_a, hit.baseline_a_rms);
  f32 baseline_b_rms_correction = g::corrected_rms_noWF(hit.baseline_b, hit.baseline_b_rms);
  // this will be fixed by grace, keep the correction now...
  if (!std::isfinite(baseline_a_rms_correction)) {
    baseline_a_rms_correction = hit.baseline_a_rms;
  }
  if (!std::isfinite(baseline_b_rms_correction)) {
    baseline_b_rms_correction = hit.baseline_b_rms;
  }
  auto quality_a = classify_side(baseline_a_rms_correction, hit.get_peak_a(), hit.baseline_a, hit.tot_high_a);
  auto quality_b = classify_side(baseline_b_rms_correction, hit.get_peak_b(), hit.baseline_b, hit.tot_high_b);

  // a side already in the High family (High/HighSat/ReprocessHigh/ReprocessHighSat)
  // reflects a large/saturated pulse on that side, and shouldn't be dragged
  // down to Low/Mid.
  auto is_high_family = [](g::HitQuality q) {
    return q == g::HitQuality::High || q == g::HitQuality::HighSat
        || q == g::HitQuality::ReprocessHigh || q == g::HitQuality::ReprocessHighSat;
  };

  bool a_saturated = is_high_family(quality_a);
  bool b_saturated = is_high_family(quality_b);

  g::HitQuality quality;
  if (a_saturated != b_saturated) {
    quality = a_saturated ? quality_a : quality_b;
  } else {
    // both saturated, or neither the worse side wins
    quality = std::min(quality_a, quality_b);
  }

  // #### paddle position classification... ####
  // position cuts only ever demote a Mid/High verdict further into Mid
  // an already-Low hit stays Low regardless of where it reconstructs
  if (!position_ok(hit)) {
    switch (quality) {
      case g::HitQuality::MidPedRMS:
        quality = g::HitQuality::MidPedRMSandPos;
        break;
      case g::HitQuality::HighSat:
        quality = g::HitQuality::MidPosSat;
        break;
      case g::HitQuality::High:
        quality = g::HitQuality::MidPos;
        break;
      case g::HitQuality::ReprocessHighSat:
        quality = g::HitQuality::MidPosSatReprocess;
        break;
      case g::HitQuality::ReprocessHigh:
        quality = g::HitQuality::MidPosReprocess;
        break;

      default:
        break;
    }
  }
  return quality;
}

/**********************************************************/

auto g::TofEvent::get_n_rbevents(u32 mask) -> u32 {
  return (mask & 0xFF);
}

/**********************************************************/

/// IEEE 754 totalOrder, the same as f32::total_cmp in rust:
/// -NaN < -inf < ... < -0 < +0 < ... < +inf < +NaN
static auto total_cmp_less(f32 a, f32 b) -> bool {
  auto key = [](f32 x) -> i32 {
    i32 bits = std::bit_cast<i32>(x);
    return bits ^ (i32)((u32)(bits >> 31) >> 1);
  };
  return key(a) < key(b);
}

auto g::TofEvent::normalize_hit_times(const g::TofPaddleTimingConstantMap &offsets) -> void {
  if (hits.size() == 0) {
    return;
  }
  if (hit_times_normalized) {
    return;
  }
  auto PI = std::numbers::pi_v<f32>;
  f32 phase0 = hits[0].phase;
  // add the corrections here 
  // 1) cable delays 
  // 2) phase
  // 3) timing offsets (paddles without a timing offset get 0)
  for (auto &h : hits) {
    f32 t0 = h.get_t0_relative() + h.get_cable_delay();
    f32 phase_diff = h.phase - phase0;
    while (phase_diff < - PI/2.0f) {
      phase_diff += 2.0f*PI;
    }
    while (phase_diff > PI/2.0f) {
      phase_diff -= 2.0f*PI;
    }
    f32 t_shift = 50.0f*phase_diff/(2.0f*PI);
    f32 offset  = 0;
    auto it     = offsets.find(h.paddle_id);
    if (it != offsets.end()) {
      offset = it->second;
    }
    h.event_t0 = t0 + t_shift - offset;
  }
  // sort by time and start the first hit at 0. Stable, as
  // sort_by in rust
  std::stable_sort(hits.begin(), hits.end(), [](const TofHit &a, const TofHit &b) {
    return total_cmp_less(a.event_t0, b.event_t0);
  });
  f32 t0_first_hit = hits[0].event_t0;
  for (auto &h : hits) {
    h.event_t0 -= t0_first_hit;
  }
  hit_times_normalized = true;
}

//------------------------------------------------------------------------

auto g::TofEvent::set_timestamp48(u64 timestamp48) -> void {
  timestamp16 = static_cast<u16>((timestamp48 >> 32) & 0xFFFF);
  timestamp32 = static_cast<u32>(timestamp48 & 0xFFFFFFFF);
}

//------------------------------------------------------------------------

auto g::TofEvent::set_event_status(u8 int_status) -> void {
  status = static_cast<EventStatus>(int_status);
}

//------------------------------------------------------------------------

auto g::TofEvent::get_event_status() const -> u8 {
  return static_cast<u8>(status);
}

//------------------------------------------------------------------------

auto g::TofEvent::get_trigger_pids(const gondola::DsiJChnPaddleIdMap& lgmap) const -> Vec<u8> {
  auto trigger_pids = Vec<u8>();
  for (auto const &hit : get_trigger_hits()) {
    u8 dsi = std::get<0>(hit);
    u8 j   = std::get<1>(hit);
    u8 ch  = std::get<2>(hit);
    // don't care about the threshold here
    //u8 thr = (u8)std::get<3>(hit);
    if (!lgmap.contains(dsi)) {
      SPDLOG_ERROR("Can not find DSI {} in LG map!", dsi);
      continue;
    } 
    if (!lgmap.at(dsi).contains(j)) {
      SPDLOG_ERROR("Can not find J {} for DSI {} in LG map!", j, dsi);
      continue;
    }
    if (!lgmap.at(dsi).at(j).contains(ch)) {
      SPDLOG_ERROR("Can not find Ch {} for DSI {} J {} in LG map!", ch, dsi, j);
      continue;
    }
    trigger_pids.push_back(lgmap.at(dsi).at(j).at(ch));
  }
  return trigger_pids;
}

/**********************************************************/

auto g::TofEvent::get_timestamp48() const -> u64 {
  return ((u64)timestamp16 << 32) | (u64)timestamp32;
}

/*************************************/

auto g::TofEvent::get_trigger_sources() const -> Vec<g::TriggerType> {
  auto t_types = Vec<g::TriggerType>();
  u16 gaps_trigger = (trigger_sources >> 5 & 0x1) == 1;
  if (gaps_trigger) {
    t_types.push_back(g::TriggerType::Gaps);
  }
  u16 any_trigger    = (trigger_sources >> 6 & 0x1) == 1;
  if (any_trigger) {
    t_types.push_back(g::TriggerType::Any);
  }
  u16 forced_trigger = (trigger_sources >> 7 & 0x1) == 1;
  if (forced_trigger) {
    t_types.push_back(g::TriggerType::Forced);
  }
  u16 track_trigger  = (trigger_sources >> 8 & 0x1) == 1;
  if (track_trigger) {
    t_types.push_back(g::TriggerType::Track);
  }
  u16 central_track_trigger
                     = (trigger_sources >> 9 & 0x1) == 1;
  if (central_track_trigger) {
    t_types.push_back(g::TriggerType::TrackCentral);
  }
  return t_types;
} 

/**********************************************************/
    
auto g::TofEvent::get_trigger_hits() const
  -> Vec<std::tuple<u8, u8, u8, g::LTBThreshold>> {
  auto hits = Vec<std::tuple<u8,u8,u8, g::LTBThreshold>>(); 
  auto dsi_j_mask_bits = std::bitset<32>(dsi_j_mask);
  u32 n_masks_needed   = dsi_j_mask_bits.count();
  if (channel_mask.size() < n_masks_needed) {
    SPDLOG_ERROR("We need {} hit masks, but only have {}! This is bad!", n_masks_needed,  channel_mask.size());
    return hits;
  }
  u8 n_mask = 0;
  for (u8 k=0;k<32;k++) {
    if ((u32)((dsi_j_mask >> k) & 0x1) == 1) {
      u8 dsi = 0;
      u8 j   = 0;
      if (k < 5) {
        dsi = 1;
        j   = k  + 1;
      } else if (k < 10) {
        dsi = 2;
        j   = k  - 5 + 1;
      } else if (k < 15) {
        dsi = 3;
        j   = k - 10 + 1;
      } else if (k < 20) {
        dsi = 4;
        j   = k - 15 + 1;
      } else if (k < 25) {
        dsi = 5;
        j   = k - 20 + 1;
      } 
      u32 channels = channel_mask[n_mask]; 
      for (u8 i=0;i<8; i++) {
        u32 ch  = LTB_CHANNELS[i];
        u32 chn = 2*i + 1; 
        int thresh_bits = (int)((channels & ch) >> (i*2));
        if (thresh_bits > 0 && thresh_bits < 255 ) { // hit over threshold
          hits.push_back(std::make_tuple(dsi, j, chn, (LTBThreshold)(thresh_bits)));
        }
      }
      n_mask += 1;
    }
  }
  return hits;
}

/**********************************************************/

auto g::TofEvent::get_rb_link_ids() const -> Vec<u8> {
  auto links = Vec<u8>();
  for (u8 k=0;k<64;k++) {
    if (((u64)(mtb_link_mask >> k) & (u64)0x1) == 1) {
      links.push_back(k);
    }
  }
  return links;
}

/**********************************************************/

auto g::TofEvent::set_trigger_hits(const Vec<std::tuple<u8, u8, u8, g::LTBThreshold>>& hits) -> void {
  // the thresholds of the 8 channel pairs, for each of the
  // 25 LTBs (bit k = (DSI - 1)*5 + J - 1 of dsi_j_mask)
  std::array<u16, 25> masks = {};
  for (const auto& [dsi, j, ch, threshold] : hits) {
    if (threshold == LTBThreshold::NoHit || threshold == LTBThreshold::Unknown) {
      continue;
    }
    if (dsi < 1 || dsi > 5 || j < 1 || j > 5 || ch < 1 || ch > 16) {
      SPDLOG_ERROR("Invalid trigger hit DSI {}, J {}, CH {}!", dsi, j, ch);
      continue;
    }
    u8  k     = (dsi - 1)*5 + (j - 1);
    u8  pair  = (ch - 1)/2;
    u16 bits  = static_cast<u16>(threshold) & 0x3;
    u16 old   = (masks[k] >> (2*pair)) & 0x3;
    if (bits > old) {
      masks[k] = (masks[k] & ~(u16)(0x3 << (2*pair))) | (u16)(bits << (2*pair));
    }
  }
  dsi_j_mask        = 0;
  channel_mask      = {};
  n_trigger_paddles = 0;
  for (u8 k=0; k<25; k++) {
    if (masks[k] == 0) {
      continue;
    }
    dsi_j_mask |= (u32)1 << k;
    channel_mask.push_back(masks[k]);
    for (u8 pair=0; pair<8; pair++) {
      if (((masks[k] >> (2*pair)) & 0x3) > 0) {
        n_trigger_paddles++;
      }
    }
  }
}

/**********************************************************/

auto g::TofEvent::set_rb_link_ids(const Vec<u8>& links) -> void {
  mtb_link_mask = 0;
  for (auto k : links) {
    if (k >= 64) {
      SPDLOG_ERROR("Invalid MTB link id {}!", k);
      continue;
    }
    mtb_link_mask |= (u64)1 << k;
  }
}

/**********************************************************/

g::TofEvent::TofEvent() {
  status       = g::EventStatus::IncompleteReadout;
  //mt_event     = g::MasterTriggerEvent();
  rb_events    = Vec<g::RBEvent>();
}

/**********************************************************/

auto g::TofEvent::set_paddlemap(const g::TofPaddleMap& paddlemap) -> void {
  for (auto &h : hits) {
    h.set_paddle(paddlemap.at(h.paddle_id));
  }
  // hits which have not been moved out of the rb_events yet
  for (auto &ev : rb_events) {
    for (auto &h : ev.hits) {
      h.set_paddle(paddlemap.at(h.paddle_id));
    }
  }
};

  
/**********************************************************/

/// Check if th eassociated RBEvents have any of their
/// mangling stati set
auto g::TofEvent::has_any_mangling() -> bool {
  for (auto const &rbev : rb_events) {
    if ((rbev.status == EventStatus::CellAndChnSyncErrors) 
    || (rbev.status == EventStatus::CellSyncErrors) 
    || (rbev.status == EventStatus::ChnSyncErrors)) {
      return true;
    }
  }
  if (status == EventStatus::AnyDataMangling) {
    return true;
  }
  return false;
}
  
/**********************************************************/
  
auto g::TofEvent::decode_depr_tofevent_size_header(u32 mask) 
  -> std::tuple<usize, usize> {
  usize rb_event_len = (mask & 0xFF)         ;
  usize miss_len     = ((mask & 0xFF00) >> 8);
  return std::make_tuple(rb_event_len, miss_len);
}


/**********************************************************/

auto g::TofEvent::from_bytestream(const Vec<u8> &stream, u64 &pos)
  -> Result<TofEvent, g::IOError> {
  spdlog::cfg::load_env_levels();
  TofEvent event = TofEvent();
  spdlog::debug("Start decoding at pos ",pos);
  u16 head = g::parse_u16(stream, pos);
  if (head != TofEvent::HEAD)  {
    auto message = std::format("End of file reached!");
    SPDLOG_ERROR(message);  
    auto err = g::IOError(g::IOError::ErrorKind::EndOfFile, message);
    return Err(err);
  }
  u8 status_version_u8     = g::parse_u8(stream, pos);
  event.status             = static_cast<EventStatus>(status_version_u8 & 0x3f);
  event.version            = (g::ProtocolVersion)(status_version_u8 & 0xc0);
  event.trigger_sources    = g::parse_u16(stream, pos);
  event.n_trigger_paddles  = g::parse_u8(stream, pos);
  event.event_id           = g::parse_u32(stream, pos);
  if (event.version == g::ProtocolVersion::V1
    || event.version == g::ProtocolVersion::V3) {
    event.n_hits_umb       = g::parse_u8(stream, pos); 
    event.n_hits_cbe       = g::parse_u8(stream, pos); 
    event.n_hits_cor       = g::parse_u8(stream, pos); 
    event.tot_edep_umb     = g::parse_f32(stream, pos); 
    event.tot_edep_cbe     = g::parse_f32(stream, pos); 
    event.tot_edep_cor     = g::parse_f32(stream, pos); 
  }
  event.quality            = static_cast<g::EventQuality>(g::parse_u8(stream, pos));
  event.timestamp32        = g::parse_u32(stream, pos);
  event.timestamp16        = g::parse_u16(stream, pos);
  event.run_id             = g::parse_u16(stream, pos);
  event.drs_dead_lost_hits = g::parse_u16(stream, pos);
  event.dsi_j_mask         = g::parse_u32(stream, pos);
  u8 n_channel_masks       = g::parse_u8(stream, pos);
  while (n_channel_masks > 0) {
    event.channel_mask.push_back(g::parse_u16(stream, pos));
    n_channel_masks -= 1;
  }
  event.mtb_link_mask      = g::parse_u64(stream, pos);
  u16 nhits                = g::parse_u16(stream, pos);
  if (nhits > 160) {
    SPDLOG_ERROR("There are way too many hits in this event (more than 160)!");  
    auto message = std::format("TofEvent has too many hits (more than paddles)!");
    auto err = g::IOError(g::IOError::ErrorKind::StreamTooLong, message);
    return Err(err);
  } 
  while (nhits > 0) {\
    auto hit_res = TofHit::from_bytestream(stream, pos);
    if (hit_res.is_ok()) {
      event.hits.push_back(hit_res.unwrap());
      nhits -= 1;
    } else {
      SPDLOG_ERROR("Unable to decode TofHits!");
      return Err(hit_res.unwrap_err());
    }
  }
  if ((event.version == g::ProtocolVersion::V2) 
    || (event.version == g::ProtocolVersion::V3)) {
    u8 n_rb_events = g::parse_u8(stream, pos);
    while (n_rb_events > 0) {
      event.rb_events.push_back(RBEvent::from_bytestream(stream, pos));
      n_rb_events -= 1;
    }
    // liftof moves the hits out of the RBEvents before writing 
    // the event. If it did not, do it here, so that all hits 
    // are in the hit vector
    if (event.hits.size() == 0) {
      event.move_hits();
    }
  }
  //std::cout << event.to_string() << std::endl;
  u16 tail = g::parse_u16(stream, pos);
  if (tail != TofEvent::TAIL) {
    auto message = std::format("Decoding of TAIL failed! Got {} instead!", tail);
    SPDLOG_ERROR(message);
    auto err = g::IOError(g::IOError::ErrorKind::WrongTailBytes, message);
    return Err(err);
  }
  return Ok(event);
}

/**********************************************************/
  
auto g::TofEvent::from_bytestream_alt(const Vec<u8> &stream, u64 &pos) 
  -> Result<TofEvent, g::IOError> {
  u16 head = g::parse_u16(stream, pos);
  if (head != TofEvent::HEAD)  {
    SPDLOG_ERROR("No header signature found!");  
    auto message = std::format("TofEvent has incorrect header!");
    auto err = g::IOError(g::IOError::ErrorKind::WrongHeaderBytes, message);
    return Err(err);
  }
  auto te = TofEvent();
  /// the compression level will always be 0 for old data
  //auto _compression_level = parse_u8(stream, pos);
  // however, since we don't use it, let's discard it completely
  pos += 1;
  te.quality              = static_cast<g::EventQuality>(g::parse_u8(stream, pos));
  // at this position is the serialized TofEventHeader. We don't have that anymore (>v0.11). 
  // However, the only information we need from it is the run id, the other fields are anyway
  // empty
  pos += 2; // for TofEventHeader::HEAD
  // FIXME - potentially dangerous for u16 overflow!
  te.run_id             = parse_u32(stream, pos);
  pos += 43 - 6;// rest of TofEventHeader 
  //let header         = TofEventHeader::from_bytestream(stream, &mut pos)?;
  // now parse the "old" MasterTriggerEvent
  pos += 2; // MasterTriggerEvent::HEAD
  te.status   = (EventStatus)g::parse_u8 (stream, pos);
  if (te.has_any_mangling()) {
    te.status = EventStatus::AnyDataMangling;
  }
  te.event_id        = g::parse_u32(stream, pos);
  auto mtb_timestamp  = g::parse_u32(stream, pos);
  auto tiu_timestamp  = g::parse_u32(stream, pos);
  auto tiu_gps32      = g::parse_u32(stream, pos);
  pos += 2;
  pos += 4;
  //auto _tiu_gps16     = g::parse_u16(stream,pos);
  //auto _crc           = g::parse_u32(stream, pos);
  u64 mt_timestamp   = (u64)(std::floor(mt_event_get_timestamp_abs48(mtb_timestamp, tiu_gps32, tiu_timestamp )/1000.0)); 
  te.timestamp32      = (u32)(mt_timestamp  & 0x00000000ffffffff );
  te.timestamp16      = (u16)((mt_timestamp & 0x0000ffff00000000 ) >> 32);
  te.trigger_sources  = g::parse_u16(stream, pos);
  te.dsi_j_mask       = g::parse_u32(stream, pos);
  auto n_channel_masks = g::parse_u8(stream, pos);
  for (u8 i = 0; i < n_channel_masks; ++i) {
    te.channel_mask.push_back(parse_u16(stream, pos));
  }
  te.mtb_link_mask      = g::parse_u64(stream, pos);
  u16 mt_event_tail     = g::parse_u16(stream, pos);
  if (mt_event_tail != TofEvent::TAIL) {
    // (tail for mt event was the same)
    SPDLOG_ERROR("Parsed TAIL from MT event is incorrect! Got {} instead of {} at pos {}", mt_event_tail, TofEvent::TAIL, pos);
  }
  ////let mt_event      = MasterTriggerEvent::from_bytestream(stream, &mut pos)?;
  auto v_sizes       = decode_depr_tofevent_size_header(g::parse_u32(stream, pos));
  for (u8 i = 0; i < std::get<0>(v_sizes); ++i) {
  //  // we are getting all waveforms for now, but we can 
  //  // discard them later
    auto next_rb_event_res = RBEvent::from_bytestream(stream, pos);
    te.rb_events.push_back(next_rb_event_res);
    //if (next_rb_event_res.is_ok()) {
  //  //println!("{}", next_rb_event);
    //  te.rb_events.push_back(next_rb_event_res.unwrap());
    //}
  }
  // in the old format, the hits are only in the RBEvents
  te.move_hits();
  u16 tail = g::parse_u16(stream, pos);
  if (tail != TofEvent::TAIL) {
    auto message = std::format("Decoding of TAIL failed! Got {} instead!", tail);
    auto err = g::IOError(g::IOError::ErrorKind::WrongTailBytes, message);
    return Err(err);
  }
  return Ok(te);
}

/**********************************************************/

auto g::TofEvent::from_tofpacket(const TofPacket &packet) -> r::Result<g::TofEvent, g::IOError> {
  TofEvent event;
  u64 _pos = 0;
  switch (packet.packet_type) {
    case PacketType::TofEvent:
      return TofEvent::from_bytestream(packet.payload, _pos);
      break;  
    case PacketType::TofEventDeprecated: 
      return TofEvent::from_bytestream_alt(packet.payload, _pos);
      break;
    default:
      SPDLOG_ERROR("Wrong packet type! {}", packet_type_to_string(packet.packet_type));
      auto message = std::format("Wrong packet type! Got {} instead!", packet_type_to_string(packet.packet_type));
      auto err = g::IOError(g::IOError::ErrorKind::WrongPacketType, message);
      return Err(err);
  }
}

//----------------------------------------------------------

auto g::TofEvent::to_bytestream() const -> Vec<u8> {
  Vec<u8> stream;
  bytestream_extend(stream, HEAD);
  //  stream.extend_from_slice(&Self::HEAD.to_le_bytes());
  u8 status_version = (u8)status | (u8)version;
  stream.push_back(status_version);
  bytestream_extend(stream, (u16)trigger_sources);
  stream.push_back(n_trigger_paddles);
  bytestream_extend(stream, event_id); 
  if (version == g::ProtocolVersion::V1 
    || version == g::ProtocolVersion::V3) {
    bytestream_extend(stream, n_hits_umb  ); 
    bytestream_extend(stream, n_hits_cbe  ); 
    bytestream_extend(stream, n_hits_cor  ); 
    bytestream_extend(stream, tot_edep_umb); 
    bytestream_extend(stream, tot_edep_cbe); 
    bytestream_extend(stream, tot_edep_cor); 
  }
  stream.push_back((u8)quality);
  bytestream_extend(stream, (u32)timestamp32);
  bytestream_extend(stream, (u16)timestamp16);
  bytestream_extend(stream, (u16)run_id);
  bytestream_extend(stream, (u16)drs_dead_lost_hits);
  bytestream_extend(stream, dsi_j_mask);
  u8 n_channel_masks  = (u8)channel_mask.size();
  stream.push_back(n_channel_masks);
  for (u8 k=0; k<n_channel_masks; k++) {
    bytestream_extend(stream, channel_mask[k]);
  }
  bytestream_extend(stream, mtb_link_mask);
  u16 nhits = (u16)hits.size();
  bytestream_extend(stream, nhits);
  for (auto const &h : hits) {
    Vec<u8> hit_bytes = h.to_bytestream();
    stream.insert(stream.end(), hit_bytes.begin(), hit_bytes.end());
  }
  // for the new (>=v0.11) event, we will always write 
  // the rb events
  if (version == ProtocolVersion::V2 
    || version == ProtocolVersion::V3) {
    stream.push_back((u8)rb_events.size());
    for (auto const &rbev : rb_events) {
      Vec<u8> rbev_stream = rbev.to_bytestream();;
      stream.insert(stream.end(), rbev_stream.begin(), rbev_stream.end());
    }
  }
  bytestream_extend(stream, TAIL);
  return stream;
}

/**********************************************************/
  
auto g::TofEvent::get_rbevent(u8 board_id) const -> const g::RBEvent&  {
  for (const auto &ev : rb_events) {
    if (ev.header.rb_id == board_id) {
      return ev;
    }
  }
  SPDLOG_ERROR("No RBEvent for board ", board_id);
  return _empty_event;
}

/**********************************************************/
  
Vec<u8> g::TofEvent::get_rbids() const {
  Vec<u8> rb_ids = Vec<u8>();
  for (const auto &ev : rb_events) {
    rb_ids.push_back(ev.header.rb_id);
  }
  return rb_ids;
}

/**********************************************************/
    
bool g::TofEvent::passed_consistency_check() {
  SPDLOG_ERROR("This is not implmented yet!");
  return false;
}

/**********************************************************/

  
//u64 g::MasterTriggerEvent::get_timestamp_gps48() const {
//  return (((u64)tiu_gps16 << 32) | (u64) tiu_gps32); 
//}
//
///*************************************/
//
//auto g::MasterTriggerEvent::get_timestamp_gps() const -> u32 {
//  return tiu_gps32;
//}
//
///*************************************/
//
//u64 g::MasterTriggerEvent::get_timestamp_abs48() const {
//  u64 gps       = (u64)get_timestamp_gps();
//  u64 ts        = (u64)timestamp;
//  if (ts < (u64)tiu_timestamp) {
//    // it has wrapped
//    ts +=  4294967295 + 1; // u32::MAX + 1
//  }
//  u64 gps_mult = 100000000 * gps; 
//  u64 ts_abs = gps_mult + ts - (u64)tiu_timestamp;
//  return ts_abs;
//}
//
///*************************************/
//
//Vec<g::TriggerType> g::MasterTriggerEvent::get_trigger_sources() const {
//  auto t_types = Vec<g::TriggerType>();
//  u16 gaps_trigger = (trigger_source >> 5 & 0x1) == 1;
//  if (gaps_trigger) {
//    t_types.push_back(g::TriggerType::Gaps);
//  }
//  u16 any_trigger    = (trigger_source >> 6 & 0x1) == 1;
//  if (any_trigger) {
//    t_types.push_back(g::TriggerType::Any);
//  }
//  u16 forced_trigger = (trigger_source >> 7 & 0x1) == 1;
//  if (forced_trigger) {
//    t_types.push_back(g::TriggerType::Forced);
//  }
//  u16 track_trigger  = (trigger_source >> 8 & 0x1) == 1;
//  if (track_trigger) {
//    t_types.push_back(g::TriggerType::Track);
//  }
//  u16 central_track_trigger
//                     = (trigger_source >> 9 & 0x1) == 1;
//  if (central_track_trigger) {
//    t_types.push_back(g::TriggerType::TrackCentral);
//  }
//  return t_types;
//} 
//
///**********************************************************/
//
//g::MasterTriggerEvent::MasterTriggerEvent() {
//  event_id       = 0; 
//  timestamp      = 0; 
//  tiu_timestamp  = 0; 
//  tiu_gps32      = 0; 
//  tiu_gps16      = 0; 
//  crc            = 0;
//  trigger_source = 0;
//  dsi_j_mask     = 0;
//  channel_mask   = Vec<u16>();
//  mtb_link_mask  = 0;
//}  
//
///**********************************************************/
//  
//auto g::MasterTriggerEvent::get_rb_link_ids() const -> Vec<u8> {
//  auto links = Vec<u8>();
//  for (u8 k=0;k<64;k++) {
//    if (((u64)(mtb_link_mask >> k) & (u64)0x1) == 1) {
//      links.push_back(k);
//    }
//  }
//  return links;
//}
//
///**********************************************************/
//    
//Vec<std::tuple<u8, u8, u8, g::LTBThreshold>> g::MasterTriggerEvent::get_trigger_hits() const {
//
//  auto hits = Vec<std::tuple<u8,u8,u8,g::LTBThreshold>>(); 
//  //let n_masks_needed = self.dsi_j_mask.count_ones() / 2 + self.dsi_j_mask.count_ones() % 2;
//  auto dsi_j_mask_bits = std::bitset<32>(dsi_j_mask);
//  u32 n_masks_needed   = dsi_j_mask_bits.count();
//  if (channel_mask.size() < n_masks_needed) {
//    SPDLOG_ERROR("We need {} hit masks, but only have {}! This is bad!", n_masks_needed, channel_mask.size());
//    return hits;
//  }
//  u8 n_mask = 0;
//  for (u8 k=0;k<32;k++) {
//    if ((u32)((dsi_j_mask >> k) & 0x1) == 1) {
//      u8 dsi = 0;
//      u8 j   = 0;
//      if (k < 5) {
//        dsi = 1;
//        j   = k  + 1;
//      } else if (k < 10) {
//        dsi = 2;
//        j   = k  - 5 + 1;
//      } else if (k < 15) {
//        dsi = 3;
//        j   = k - 10 + 1;
//      } else if (k < 20) {
//        dsi = 4;
//        j   = k - 15 + 1;
//      } else if (k < 25) {
//        dsi = 5;
//        j   = k - 20 + 1;
//      } 
//      u32 channels = channel_mask[n_mask]; 
//      for (u8 i=0;i<8; i++) {
//        u32 ch  = LTB_CHANNELS[i];
//        u32 chn = 2*i + 1; 
//        //for (i,ch) in LTB_CHANNELS.iter().enumerate() {
//        //let chn = ch + 1;
//        //println!("i,ch {}, {}", i, ch);
//        u32 thresh_bits = (u8)((channels & ch) >> (i*2));
//        //println!("thresh_bits {}", thresh_bits);
//        if (thresh_bits > 0) { // hit over threshold
//          hits.push_back(std::make_tuple(dsi, j, chn, (LTBThreshold)(thresh_bits)));
//        }
//      }
//      n_mask += 1;
//    }
//  }
//  return hits;
//}
//
//
///*************************************/
//
//g::MasterTriggerEvent g::MasterTriggerEvent::from_bytestream(const Vec<u8> &bytestream,
//                                                          u64 &pos) {
//
//  g::MasterTriggerEvent event;
//  
//  // HACK - we make this compatible with the old data, 
//  // but old data won't be useful
//  //usize n_ltbs = 20;
//  //// now we have to figure out if we have 20 or 25 
//  //// LTBS
//  //usize packet_size = MasterTriggerEvent::get_packet_size(bytestream,
//  //                                                        pos);
//  //if (packet_size == MasterTriggerEvent::SIZE_LTB20) {
//  //  n_ltbs = 20;
//  //  event = MasterTriggerEvent(n_ltbs);
//  //} else if (packet_size == MasterTriggerEvent::SIZE_LTB25) {
//  //  n_ltbs = 25;
//  //  event = MasterTriggerEvent(n_ltbs);
//  //} else {
//  //  log_error("Size matches neither 20 nor 25 LTBs!");
//  //  return event;
//  //}
//  
//  u16 header = g::parse_u16(bytestream, pos);
//  if (header != g::MasterTriggerEvent::HEAD) {
//    SPDLOG_ERROR("Wrong header signature!");
//    return event;
//  }
//  event.event_status   = (EventStatus)g::parse_u8 (bytestream, pos);
//  event.event_id       = g::parse_u32(bytestream, pos);
//  event.timestamp      = g::parse_u32(bytestream, pos);
//  event.tiu_timestamp  = g::parse_u32(bytestream, pos);
//  event.tiu_gps32      = g::parse_u32(bytestream, pos);
//  event.tiu_gps16      = g::parse_u16(bytestream, pos);
//  event.crc            = g::parse_u32(bytestream, pos);
//  event.trigger_source = g::parse_u16(bytestream, pos);
//  event.dsi_j_mask     = g::parse_u32(bytestream, pos);
//  u8 n_channel_masks   = g::parse_u8 (bytestream, pos);
//  for (u8 k=0;k<n_channel_masks;k++) {
//  //for _ in 0..n_channel_masks {
//    event.channel_mask.push_back(g::parse_u16(bytestream, pos));
//  }
//  event.mtb_link_mask  = g::parse_u64(bytestream, pos);
//
//  // just search the next footer and don't fill the deprecated fields
//  //bool has_ended = false;
//  //u64 tail_pos = search_for_2byte_marker(bytestream,0x55,has_ended,pos);   
//  u16 tail = g::parse_u16(bytestream, pos);
//  if (tail != g::MasterTriggerEvent::TAIL) {
//    SPDLOG_ERROR("Invalid tail signature!");
//  }
//  //event.n_paddles          = g::parse_u8 (bytestream, pos);
//
//  //event.set_board_mask(g::parse_u3h2(bytestream, pos));
//  //// FIXME
//  //for (usize k=0;k<n_ltbs;k++) {
//  //  u32 hitmask = g::parse_u32(bytestream, pos);
//  //  event.set_hit_mask(k, hitmask);
//  //}
//  //event.crc = g::parse_u32(bytestream, pos);
//  //u8 tail_a = g::parse_u8 (bytestream, pos);
//  //u8 tail_b = g::parse_u8 (bytestream, pos);
//  //if (tail_a == 85 && tail_b == 85) {
//  //  log_debug("Correct tail found!");
//  //}
//  //else if (tail_a == 85 && tail_b == 5) {
//  //  log_warn("Tail for version 0.6.0/0.6.1 found");
//  //} else {
//  //  log_error("Tail is messed up. See comment for version 0.6.0/0.6.1 in CHANGELOG! We got " << tail_a << " " << tail_b << " but were expecting 85 5");
//  //}
//  return event;
//}
//
//auto g::MasterTriggerEvent::to_string() const -> std::string {
//  std::string repr = "<MasterTriggerEvent";
//  repr += std::format("\n  event_status  : {}",(u8)event_status ); 
//  repr += std::format("\n  event_id      : {}",event_id     ); 
//  repr += std::format("\n  timestamp     : {}",timestamp    ); 
//  repr += std::format("\n  tiu_timestamp : {}",tiu_timestamp); 
//  repr += std::format("\n  tiu_gps32     : {}",tiu_gps32    ); 
//  repr += std::format("\n  tiu_gps16     : {}",tiu_gps16    ); 
//  repr += std::format("\n  crc           : {}",crc          );
//  repr += "\n** Trigger Sources **";
//  for (const auto &ts : get_trigger_sources()) {
//    repr += std::format("\n -- {}", (u8)ts);
//  }
//  repr += "\n** Trigger Hits **";
//  for (const auto &h : get_trigger_hits()) {
//    repr += std::format("\n -- {} {} {} {}", std::get<0>(h), std::get<1>(h), std::get<2>(h), (u8)std::get<3>(h));
//  }
//  repr += "\n** MTB Link IDs **";
//  for (const u8 &lid : get_rb_link_ids()) {
//    repr += std::format("\n -- {}", lid);
//  }
//  repr += ">";
//  return repr;
//}

/*************************************/

auto g::TofEvent::get_hits() const -> Vec<g::TofHit> {
  Vec<g::TofHit> all_hits = hits;
  for (auto const &rb : rb_events) {
    all_hits.insert(all_hits.end(), rb.hits.begin(), rb.hits.end());
  }
  return all_hits;
}

/*************************************/

auto g::TofEvent::move_hits() -> void {
  for (auto &rb : rb_events) {
    hits.insert(hits.end(),
                std::make_move_iterator(rb.hits.begin()),
                std::make_move_iterator(rb.hits.end()));
    rb.hits.clear();
  }
}

/*************************************/

auto g::TofEvent::strip_rbevents() -> void {
  move_hits();
  rb_events.clear();
}

/*************************************/

auto g::TofEvent::to_string() const -> std::string {
  std::string repr = std::format("<TofEvent (version {})", pversion_to_string(version));
  repr += std::format("\n  EventID          : {}", event_id);
  repr += std::format("\n  RunID            : {}", run_id);
  repr += std::format("\n  EventStatus      : {}", (u8)status);
  repr += std::format("\n  Quality          : {}", (u8)quality);
  //repr += std::format("\n  TriggerSources   : {:?}", get_trigger_sources()));
  repr += std::format("\n  NTrigPaddles     : {}", n_trigger_paddles);
  repr += std::format("\n  DRS dead hits    : {}", drs_dead_lost_hits);
  repr += std::format("\n  timestamp32      : {}", timestamp32); 
  repr += std::format("\n  timestamp16      : {}", timestamp16); 
  //repr += std::format("\n   |-> timestamp48 : {}", get_timestamp48()); 
  if (version == g::ProtocolVersion::V1) {
    repr += "\n ---- V1 variables ----";
    repr += std::format("\n n_hits_umb   : {}", n_hits_umb  );   
    repr += std::format("\n n_hits_cbe   : {}", n_hits_cbe  );   
    repr += std::format("\n n_hits_cor   : {}", n_hits_cor  );   
    repr += std::format("\n tot_edep_umb : {}", tot_edep_umb); 
    repr += std::format("\n tot_edep_cbe : {}", tot_edep_cbe); 
    repr += std::format("\n tot_edep_cor : {}", tot_edep_cor); 
  }
  //repr += &(format!("\n  ** ** TRIGGER HITS (DSI/J/CH) [{} LTBS] ** **", self.dsi_j_mask.count_ones()));
  //for k in self.get_trigger_hits() {
  //  repr += &(format!("\n  => {}/{}/({},{}) ({}) ", k.0, k.1, k.2.0, k.2.1, k.3));
  //}  
  //repr += "\n  ** ** MTB LINK IDs ** **";
  //let mut mtblink_str = String::from("\n  => ");
  //for k in self.get_rb_link_ids() {
  //  mtblink_str += &(format!("{} ", k))
  //}  
  //repr += &mtblink_str;
  //repr += &(format!("\n  == Trigger hits {}, expected RBEvents {}",
  //        self.get_trigger_hits().len(),
  //        self.get_rb_link_ids().len()));
  //repr += &String::from("\n  ** ** ** HITS ** ** **");
  //for h in &self.hits {
  //  repr += &(format!("\n  {}", h));
  //}  
  //if self.rb_events.len() > 0 {
  //  repr += &format!("\n -- has {} RBEvents with waveforms!", self.rb_events.len());
  //  repr += "\n -- -- boards: ";
  //  for b in &self.rb_events {
  //    repr += &format!("{} ", b.header.rb_id);
  //  }
  //}  
  repr += "\n  n RBEvents    : " + std::to_string(rb_events.size() )     ;    
  repr += "\n  n TofHits     : " + std::to_string(hits.size() )     ;    
  repr += ">"; 
  //std::string repr = "<TofEvent\n";
  ////repr += "  " + header.to_string()   + "\n";
  ////repr += "  " + mt_event.to_string() + "\n";
  //repr += ".. .. ..\n";
  //repr += "  n RBEvents    : " + std::to_string(rb_events.size() )     ;
  return repr;
}


g::RBWaveform g::RBWaveform::from_bytestream(const Vec<u8> &stream,
                                       u64 &pos) {
  RBWaveform wf = RBWaveform();
  u16 head = g::parse_u16(stream, pos);
  if (head != RBWaveform::HEAD)  {
    //log_error("[RBEvent::from_bytestream] Header signature invalid!");  
    return wf;
  }
  wf.event_id     = g::parse_u32(stream, pos);
  wf.rb_id        = g::parse_u8(stream, pos);
  wf.rb_channel_a = g::parse_u8(stream, pos); 
  wf.rb_channel_b = g::parse_u8(stream, pos);
  wf.stop_cell    = g::parse_u16(stream, pos);
  Vec<u8>::const_iterator start = stream.begin() + pos;
  Vec<u8>::const_iterator end   = stream.begin() + pos + 2*NWORDS;    // 2*NWORDS because stream is Vec::<u8> and it is 16 bit words.
  Vec<u8> data_a(start, end);
  wf.adc_a = u8_to_u16(data_a);
  pos += 2*NWORDS;
  start = stream.begin() + pos;
  end   = stream.begin() + pos + 2*NWORDS;
  Vec<u8> data_b(start, end);
  wf.adc_b = u8_to_u16(data_b);
  u16 tail   = g::parse_u16(stream, pos);
  if (tail != RBWaveform::TAIL) {
    SPDLOG_ERROR("After parsing, we found an invalid tail signature {}", tail);
  }
  return wf;
} 

auto g::RBWaveform::to_string() const -> std::string {
  std::string repr = "<RBWaveform";
  //repr += std::format("\n  format test {:.2f}", get_time_a() );
  repr += std::format("\n  Event ID  : {}", event_id);
  repr += std::format("\n  RB        : {}", rb_id);
  repr += std::format("\n  Channel A : {}", rb_channel_a);
  repr += std::format("\n  Channel B : {}", rb_channel_b);
  repr += std::format("\n  Stop cell : {}", stop_cell);
  if (adc_a.size() >= 273) {
    repr += std::format("\n  adc[{}]    : .. {} {} {} ..", adc_a.size(), adc_a[270], adc_a[271], adc_a[272]);
  } else {
    repr += std::format("\n  adc [{}/corrupt?]", adc_a.size());
  }
  if (adc_b.size() >= 273) {
    repr += std::format("\n  adc[{}]    : .. {} {} {} ..", adc_b.size(), adc_b[270], adc_b[271], adc_b[272]);
  } else {
    repr += std::format("\n  adc [{}/corrupt?]", adc_b.size());
  }
  repr += ">";
  return repr;
}



