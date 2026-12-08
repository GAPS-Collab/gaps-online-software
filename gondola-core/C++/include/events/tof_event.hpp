/// This file is part of gaps-online-software and published 
/// under the GPLv3 license
#pragma once 

#include "result/result.h"
#include "gondola.hpp"
#include "version.h"
#include "events/event_status.hpp"
#include "events/event_quality.hpp"
#include "events/trigger.hpp"
#include "events/rb_event.hpp"
#include "packets/tof_packet.h"
#include "database.h"

namespace gondola {

  /// A container accounting for a "complete" event of the Tof
  /// including:
  /// - A MasterTriggerEvent
  /// - Possible monitoring data for readoutboards
  /// - A number of Readoutboardevents (each with 
  ///   header and the number of active channels) 
  /// - A number of MissingHits. These are such 
  ///   where the MTB claims we should see data 
  ///   in one of the RBs, but we do not have 
  ///   any.
  struct TofEvent {
    static constexpr u16 HEAD = 0xAAAA;
    static constexpr u16 TAIL = 0x5555;
 
    ProtocolVersion version        ;
    EventStatus     status         ;
    EventQuality    quality        ;
    /// Encoded fired triggers. Multiple triggers can fire, this is 
    /// what comes from the main trigger board and will get decoded 
    /// into the "usual" types.
    u16             trigger_sources = 0;
    /// the number of triggered paddles coming
    /// from the MTB directly. This might NOT be
    /// the same as the number of hits!
    u8          n_trigger_paddles  = 0;
    u32         event_id           = 0;
    u16         run_id             = 0;
    u32         timestamp32        = 0;
    u16         timestamp16        = 0;
    // deprecated, won't get serialized
    //u16         primary_beta      ;
    //u16         primary_charge    ;

    u16         drs_dead_lost_hits = 0;
    /// the LTBs with triggered channels, one bit per
    /// (DSI, J): bit (DSI - 1)*5 + J - 1
    u32         dsi_j_mask         = 0;
    /// for each set bit of dsi_j_mask (in increasing order) the
    /// thresholds of the 8 channel pairs of that LTB, 2 bits each
    Vec<u16>    channel_mask       = {};
    /// the readout boards to read out, one bit per MTB link id
    u64         mtb_link_mask      = 0;

    // flight computer event variable packet
    u8          n_hits_umb         = 0;
    u8          n_hits_cbe         = 0;
    u8          n_hits_cor         = 0;
    f32         tot_edep_umb       = 0;
    f32         tot_edep_cbe       = 0;
    f32         tot_edep_cor       = 0;
    //MasterTriggerEvent mt_event;

    /// A container holding the individual events from all RBs with 
    /// triggers in this event  
    Vec<RBEvent>      rb_events = {};
    /// All hits of the event. This is the only place where
    /// hits are kept once an event is complete, the RBEvents
    /// only keep their waveforms (see move_hits)
    Vec<TofHit>       hits      = {};
    /// Set by normalize_hit_times, further calls do nothing.
    /// Not serialized.
    bool              hit_times_normalized = false;

    TofEvent();
  
    /**
     * Factory function for TofEvents.
     *
     * Deserialize a TofEvetn from a vector of of bytes
     *
     * @param bytestream: Byte representation of a TofEvent, or 
     *                    including such a representation at pos
     * @param pos       : Expected position of TofEvent::HEAD in 
     *                    the stream
     *
     */
    static auto from_bytestream(const Vec<u8> &bytestream, u64 &pos)
      -> r::Result<TofEvent, IOError>;

    /// Allows to get TofEvent from a packet 
    /// of the deprecate packet type TofEventDeprecated.
    /// This packet type was formerly known as TofEvent
    ///
    /// This will produce an event with rbevents & hits.
    /// The hits are moved out of the rbevents (see move_hits).
    static auto from_bytestream_alt(const Vec<u8> &bytestream, u64 &pos)
      -> r::Result<TofEvent, IOError>;
  
    /**
     * Factory function for TofEvents.
     *
     * Unpack the TofPacket, return an 
     * empty event in case the packet 
     * is not of PacketType::TofPacket
     *
     * @param packet: TofPacket with 
     *                PacketType::TofPacket 
     *                
     */
    static auto from_tofpacket(const TofPacket &packet)
      -> r::Result<TofEvent, IOError>;

    auto to_bytestream() const -> Vec<u8>;

    /// set a TofPaddle, that is enrich every tofhit with information
    /// about the corresponding paddle
    auto set_paddlemap(const TofPaddleMap&) -> void;
    
    /// Ensure compatibility with older data, which 
    /// contained a different type of TofEvent
    static auto decode_depr_tofevent_size_header(u32 mask) -> std::tuple<usize,usize>; 
      
    static auto get_n_rbevents(u32 mask) -> u32;
    /// Get all hits of the event. Hits which have not been 
    /// moved out of the rb_events yet (see move_hits) are
    /// included as well.
    auto get_hits() const -> Vec<TofHit>;

    /// Move hits out of RBEvents and into the general 
    /// hit vector (appended to hits).
    ///
    /// This should be done once an event is complete.
    /// The RBEvents keep the associated waveforms, but 
    /// the hits all move into a single vector
    auto move_hits() -> void;

    /// Remove any RBEvents from the event. 
    ///
    /// This will move the hits out of the 
    /// RBEvents and put them in the hit vector.
    auto strip_rbevents() -> void;
    /// Apply all event-wide corrections to the hit times: cable
    /// delays, the global ch9 phase and the paddle timing offsets.
    /// After that, the hits are sorted by event_t0, and the first 
    /// hit is set to 0. Needs set_paddlemap first.
    ///
    /// This is only done once per event (see 
    /// hit_times_normalized), further calls do nothing.
    /// Same as normalize_hit_times in the rust library.
    ///
    /// # Arguments
    ///
    ///   * offsets : paddle id -> timing offset (ns), paddles
    ///               without an entry get 0
    auto normalize_hit_times(const TofPaddleTimingConstantMap &offsets) -> void;
    auto get_trigger_pids(const gondola::DsiJChnPaddleIdMap& lgmap) const -> Vec<u8>;

    /// Check if th eassociated RBEvents have any of their
    /// mangling stati set
    auto has_any_mangling() -> bool;
    
    /// string representation for printing
    auto to_string() const -> std::string;
  
    /**
     * Get the rb event for a specific board id.
     */
    auto get_rbevent(u8 board_id) const -> const RBEvent&; 
 
    /// Get the ids of the readoutboards participating in 
    /// the event
    auto get_rbids() const -> Vec<u8>;
    
    // combined timestamp
    auto get_timestamp48() const -> u64;
    // settter needed for pybindings
    auto set_timestamp48(u64 timestamp48) -> void; 
   
    auto get_rb_link_ids() const -> Vec<u8>;
    
    /// Get the combination of triggered DSI/J/CH on 
    /// the MTB which formed the trigger. This does 
    /// not include further hits which fall into the 
    /// integration window. For those, se rb_link_mask
    ///
    /// The returned values follow the TOF convention
    /// to start with 1, so that we can use them to 
    /// look up LTB ids in the db.
    ///
    /// # Returns
    ///
    ///   Vec<(hit)> where hit is (DSI, J, CH) 
    auto get_trigger_hits() const -> Vec<std::tuple<u8, u8, u8, LTBThreshold>>;

    /// Set the trigger hits the way the MTB writes them
    /// (dsi_j_mask, channel_mask and n_trigger_paddles), the
    /// inverse of get_trigger_hits. If several hits are on the
    /// same pair of LTB channels (the two ends of a paddle), the
    /// highest threshold is kept.
    ///
    /// # Arguments
    ///
    ///   * hits : (DSI 1-5, J 1-5, LTB channel 1-16, threshold),
    ///            hits with LTBThreshold::NoHit or Unknown are
    ///            ignored
    auto set_trigger_hits(const Vec<std::tuple<u8, u8, u8, LTBThreshold>>& hits) -> void;

    /// Set mtb_link_mask from the MTB link ids of the readout
    /// boards, the inverse of get_rb_link_ids
    auto set_rb_link_ids(const Vec<u8>& links) -> void;
    /// Get the trigger sources from trigger source byte
    auto get_trigger_sources() const -> Vec<TriggerType>; 
    
    auto set_event_status(u8 int_status) -> void;
    auto get_event_status() const -> u8;   

    private:
      /**
       * Check if there are more than one RBEvent per board
       * and if the eventids are matching up.
       */
      auto passed_consistency_check() -> bool;
  
      /// an empty event, which can be returned 
      /// in case of a null result.
      RBEvent _empty_event = RBEvent();
  };
  
  std::ostream& operator<<(std::ostream& os, const gondola::TofEvent& et);

}
