#! /usr/bin/env python 

"""
Loop over the meta data files and combine them
"""

from pathlib import Path
import tqdm

import numpy as np
import gondola as go

# suppress annoying warning
import os
os.environ["NUMEXPR_MAX_THREADS"] = "16"

# check if gondola version satisfies required script version 
REQUIRED_VERSION = "0.12.36" 
if not go.version_at_least(REQUIRED_VERSION):
    print(f'ERROR - got version {go.get_version_major()}.{go.get_version_minor()}.{go.get_version_patch()}')
    raise ImportError(f"gondola needs to be at least version {REQUIRED_VERSION}! Please update your dependency (e.g. uv lock --upgrade")

if __name__ == '__main__':

    import argparse

    parser      = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--l0-dir', default=Path('/data/stoessl/flight/L0-remerged'),\
                        help='A directory with L0 (caraspace) files',\
                        type=Path,
                        )
    parser.add_argument('--first-run-id', default=None,\
                        help='Restrict to run ids >= --first-run-id',\
                        type=int,
                        )
    parser.add_argument('--last-run-id', default=None,\
                        help='Restrict to run ids <= --last-run-id',\
                        type=int,
                        )
    args = parser.parse_args() 

    run_dirs = sorted(args.l0_dir.glob('*'))  
    all_runs = go.run.RunMeta() 
    all_runs.start_gps_time  = np.inf
    all_runs.stop_gps_time   = 0
    all_runs.start_gcu_time  = np.inf 
    all_runs.stop_gcu_time   = 0  
    for r in tqdm.tqdm(run_dirs):
        run_id = r.name 
        try:
            int(run_id) 
        except ValueError:
            print (f'-> [ERROR] can not extract run id from {run_id}') 
            continue 
        run_id = int(run_id) 
        if args.first_run_id is not None:
            if run_id < args.first_run_id:
                continue
        if args.last_run_id is not None:
            if run_id > args.last_run_id:
                continue
        rs = go.run.RunMeta.load(r / f'run{run_id}.meta.toml')
        all_runs.n_events += rs.n_events
        all_runs.missing_evids += rs.missing_evids 
        all_runs.runtime_h     += rs.runtime_h 
        all_runs.n_track_trgs  += rs.n_track_trgs 
        all_runs.n_gaps_trgs   += rs.n_gaps_trgs 
        if rs.start_gps_time < all_runs.start_gps_time:
            all_runs.start_gps_time = rs.start_gps_time
        if rs.start_gcu_time < all_runs.start_gcu_time:
            all_runs.start_gcu_time = rs.start_gcu_time
        if rs.stop_gps_time > all_runs.stop_gps_time:
            all_runs.stop_gps_time = rs.stop_gps_time
        if rs.stop_gcu_time > all_runs.stop_gcu_time:
            all_runs.stop_gcu_time = rs.stop_gcu_time
        actual_runtime = all_runs.stop_gcu_time - all_runs.start_gcu_time
        print (all_runs)
        print ('------------------------------------')
        print (f'Total runtime : {actual_runtime/(3600*24):.3f} days!') 
        print (f'Avg rate      : {all_runs.n_events/(actual_runtime):.3f}')
        print (f'Avg rate track: {all_runs.n_track_trgs/(actual_runtime):.3f}')
        print (f'Avg rate gaps : {all_runs.n_gaps_trgs/(actual_runtime):.3f}')
        print (f'Missing events: {100*all_runs.missing_evids/all_runs.n_events:.2f}%') 
