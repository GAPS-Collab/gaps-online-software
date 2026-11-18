//! The following file is part of gaps-online-software and published 
//! under the GPLv3 license
//! Global constants for TOF operations
//!
//! ISSUES:
//! * there might be constants defined elsewhere,
//!   also we are defining constants in .toml files
//!   now. There is an active issue #18
//!

/// A generic pattern for online files, matching most types 
pub static GENERIC_ONLINE_FILE_PATTERN : &str = r"Run\d+_\d+\.(\d{6})_(\d{6})(UTC)?(\.tofsum|\.tof)?\.gaps$";
pub static GENERIC_ONLINE_FILE_PATTERN_CAPTURE : &str = r"Run(?P<run>\d+)_(?P<subrun>\d+)\.(?P<utctime>\d{6}_\d{6})(UTC)?(\.tofsum|\.tof)?\.gaps$";
pub static GENERIC_TELEMETRY_FILE_PATTERN_CAPTURE : &str = r"RAW(?P<utctime>\d{6}_\d{6})(UTC)?.bin$";

/// The TimeStamp format for Human readable timestamps
pub static HUMAN_TIMESTAMP_FORMAT : &str = "%y%m%d_%H%M%S%Z"; 

/// Reference time for un-wrapping the 48bit GPS timestamps
/// (MTB timestamp16/timestamp32, 10ns ticks since the UNIX epoch).
///
/// Only the lower 48 bits are transmitted, which wrap every 
/// 2^48 * 10ns = 32.58 days. The upper bits are chosen such 
/// that the timestamp is the one closest to this reference. 
/// Timestamps are therefore only valid within +- 16.29 days
/// around it.
///
/// Value: 2025-12-28 00:00:00 UTC (middle of the 2025/26 flight,
/// 2025-12-15 - 2026-01-09) -> valid window is 
/// 2025-12-11 17:03 UTC - 2026-01-13 06:56 UTC 
///
/// <div class="warning">This MUST be changed for any data taken outside 
/// of that window (e.g. the next flight)!</div>
pub const GPS_TIMESTAMP48_REFERENCE : u64 = 1766880000 * 100_000_000;

/// Expand a 48bit GPS timestamp (10ns ticks) to the full
/// timestamp since the UNIX epoch, by choosing the 
/// 2^48 period which is closest to GPS_TIMESTAMP48_REFERENCE
pub const fn expand_gps_timestamp48(ts48 : u64) -> u64 {
  const PERIOD : u64 = 1 << 48;
  let ts48 = ts48 & (PERIOD - 1);
  let full = (GPS_TIMESTAMP48_REFERENCE & !(PERIOD - 1)) | ts48;
  if full > GPS_TIMESTAMP48_REFERENCE + PERIOD/2 {
    full - PERIOD
  } else if full + PERIOD/2 < GPS_TIMESTAMP48_REFERENCE {
    full + PERIOD
  } else {
    full
  }
}

#[test]
fn expand_gps_timestamp48_flight() {
  const PERIOD : u64 = 1 << 48;
  // 2025-12-15 00:00 UTC (before the rollover on 2026-01-06 01:27 UTC)
  let t0 : u64 = 1765756800 * 100_000_000;
  assert_eq!(expand_gps_timestamp48(t0 % PERIOD), t0);
  // 2026-01-09 23:59:59 UTC (after the rollover)
  let t1 : u64 = 1768003199 * 100_000_000;
  assert_eq!(expand_gps_timestamp48(t1 % PERIOD), t1);
  // just before and after the rollover
  let tr : u64 = 0x274 * PERIOD;
  assert_eq!(expand_gps_timestamp48((tr - 1) % PERIOD), tr - 1);
  assert_eq!(expand_gps_timestamp48(tr % PERIOD), tr);
}

/// Speed of light in the scintillator paddles
/// (divine number from the TOF team)
/// This value is in cm/ns
pub const C_LIGHT_PADDLE : f32 = 15.4; 

/// Speed of light in the harting cables
/// (divine number from the TOF team)
/// This value is in cm/ns
pub const C_LIGHT_CABLE : f32 = 24.6;

/// Number of AVAILABLE slots for LocalTriggerBoards
pub const N_LTBS : usize = 25;

/// Number of AVAILABLE channels per each LocalTriggerBoard
pub const N_CHN_PER_LTB : usize = 16;

/// Number of Channels on the readoutboards
pub const NCHN          : usize = 9;  

/// Number of entries for each waveform (voltage and timing each)
pub const NWORDS        : usize = 1024;

/// Masks for 32 bits commands (byte packets)
///
pub const MASK_CMD_8BIT  : u32 = 0x000000FF;
pub const MASK_CMD_16BIT : u32 = 0x0000FFFF;
pub const MASK_CMD_24BIT : u32 = 0x00FFFFFF;
pub const MASK_CMD_32BIT : u32 = 0xFFFFFFFF;
/// Padding for 32 bits commands (byte packets)
///
pub const PAD_CMD_32BIT  : u32 = 0x00000000;

/// Si(Li) wafer detector radius, with guardring and all
pub const SILI_RADIUS : f32 = 5.0;

// These are just for fun 

/// Make a nice ASCII logo for the liftof of flight code
pub const LIFTOF_LOGO_SHOW  : &str  = "
                                  ___                         ___           ___     
                                 /\\__\\                       /\\  \\         /\\__\\    
                    ___         /:/ _/_         ___         /::\\  \\       /:/ _/_   
                   /\\__\\       /:/ /\\__\\       /\\__\\       /:/\\:\\  \\     /:/ /\\__\\  
    ___     ___   /:/__/      /:/ /:/  /      /:/  /      /:/  \\:\\  \\   /:/ /:/  /  
   /\\  \\   /\\__\\ /::\\  \\     /:/_/:/  /      /:/__/      /:/__/ \\:\\__\\ /:/_/:/  /   
   \\:\\  \\ /:/  / \\/\\:\\  \\__  \\:\\/:/  /      /::\\  \\      \\:\\  \\ /:/  / \\:\\/:/  /    
    \\:\\  /:/  /   ~~\\:\\/\\__\\  \\::/__/      /:/\\:\\  \\      \\:\\  /:/  /   \\::/__/     
     \\:\\/:/  /       \\::/  /   \\:\\  \\      \\/__\\:\\  \\      \\:\\/:/  /     \\:\\  \\     
      \\::/  /        /:/  /     \\:\\__\\          \\:\\__\\      \\::/  /       \\:\\__\\    
       \\/__/         \\/__/       \\/__/           \\/__/       \\/__/         \\/__/    

          (LIFTOF - liftof is for tof, Version 0.11.x 'PAKII', Aug 2025)
          >> with undying support from the Hawaiian islands \u{1f30a}\u{1f308}\u{1f965}\u{1f334}

          * Documentation
          ==> GitHub   https://github.com/GAPS-Collab/gaps-online-software/tree/PAKII-0.11
          ==> API docs https://gaps-collab.github.io/gaps-online-software/

  ";




