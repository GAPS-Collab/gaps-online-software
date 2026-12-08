"""
Deal with data & meta data. Data in the GAPS experiment is 
grouped by "run", where one run is a consecutive time of 
ininterrupted data taking with the same configuration 
"""

from dataclasses import dataclass
from fancy_dataclass import TOMLDataclass
from .io import get_utc_timestamp_from_unix 


@dataclass 
class RunMeta(TOMLDataclass): 
    """
    Write out some statistics for this run and 
    write it ultimately to a .toml file on disk
    """
    start_gps_time  : float = 0 
    stop_gps_time   : float = 0
    start_gcu_time  : float = 0
    stop_gcu_time   : float = 0
    run_id          : int   = 0
    start_event_id  : int   = 0
    stop_event_id   : int   = 0
    missing_evids   : int   = 0
    # I wish this was possible. However, if the 
    # TOF packet is missing, we can't identify 
    # the run id... There is a workaroudn, we 
    # can definitely infer it from its location in 
    # the stream, but this might involve a different 
    # mechanism than our original bootstrapping
    #missing_tofpack : int   = 0
    runtime_h       : float = 0
    n_events        : int   = 0
    avg_rate        : float = 0
    # the number of track triggers in the file 
    n_track_trgs    : int   = 0 
    # the number of gaps triggers in the file
    n_gaps_trgs     : int   = 0

    def __repr__(self) -> str: 
        repr = '<RunMeta:' 
        repr += f"\n  Run ID               : {self.run_id}" 
        repr += f"\n  Start [GPS]          : {self.start_gps_time} // {get_utc_timestamp_from_unix(self.start_gps_time)}" 
        repr += f"\n  Stop  [GPS]          : {self.stop_gps_time} // {get_utc_timestamp_from_unix(self.stop_gps_time)}" 
        repr += f"\n  Start [GCU]          : {self.start_gcu_time} // {get_utc_timestamp_from_unix(self.start_gcu_time)}"
        repr += f"\n  Stop  [GCU]          : {self.stop_gcu_time} // {get_utc_timestamp_from_unix(self.stop_gcu_time)}" 
        repr += f"\n    -> Runtime [h]     : {float(self.runtime_h):.2}"
        repr += f"\n  Start/Stop Event ID  : {self.start_event_id} / {self.stop_event_id}"
        repr += f"\n    -> NEvents {self.n_events}" 
        repr += f"\n    -> Missing {self.missing_evids}"
        repr += f"\n  Triggers:"
        repr += f"\n    -> Tracks  {self.n_track_trgs}" 
        repr += f"\n    -> GAPS    {self.n_gaps_trgs}"
        repr += f"\n  Average rate         : {float(self.avg_rate):.2}>"
        return repr        
