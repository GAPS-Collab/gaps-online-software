#! /usr/bin/env python 

"""
Read meta data .toml files and check if the caraspace files are consistent. 
Since caraspace files have been created by bootstrapl0.py, this does not 
catch any issue with the bootstrapping itself, but can at least tell us 
wether how merging different data sources with the bootstrapped stream 
was successful
"""

from pathlib import Path
import tqdm
import pickle

import gondola as go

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
    parser.add_argument('--run-id', default=None,\
                        help='Only check this specific run id. If None, loop through all runs',\
                        type=int,
                        )
    parser.add_argument('--telemetry-packet-name', default='TofPacket.RBWaveform',\
                        help='The name for the packets we want to specifically check for triggers',\
                        type=str,
                        )
    parser.add_argument('--count-triggers', default=False, action='store_true',\
                        help='Count the individual triggers. This requires to unpack the telemetry packets and might thus take some time')
    args = parser.parse_args() 

    # config 
    rbwfname = 'RBWaveform'
    # check for missing events which are not accounted for in the 
    # .toml files
    unaccounted = dict()
 
    run_dirs = sorted(args.l0_dir.glob('*'))  
    for r in run_dirs:
        run_id = r.name 
        try:
            int(run_id) 
        except ValueError:
            print (f'-> [ERROR] can not extract run id from {run_id}') 
            continue 
        run_id = int(run_id) 
        #if run_id > 10010:
        #    continue
        if run_id != args.run_id and args.run_id is not None:
            continue
        rs = go.run.RunMeta.load(r / f'run{run_id}.meta.toml') 
        reader = go.io.CRReader(str(r))

        # counting        
        global_index  = dict()
        n_frames = 0 
        for frame in reader:
            n_frames += 1 
            for k in frame.index:
                if k in global_index:
                    global_index[k] += 1 
                else:
                    global_index[k] = 1

        
        print(f'---- ---- ---- ---- RUN {run_id} ---- ---- ---- ----') 
        print(rs)    
        print('.... .... .... .... .... .... .... .... .... .... ....')
        print(f'=> Found the following packets in the frames:')
        for k in global_index:
            print (f'    + {k} \t\t: {global_index[k]}')
            missing = n_frames - global_index[k]
            if missing != rs.missing_evids:
                print (f'      - missing unaccounted: {missing - rs.missing_evids}') 
                unaccounted[run_id] = (k, global_index[k]) 
    for k in unaccounted:
        print (k, unaccounted[k])


    #input_fnames = []
    #n_dir        = 0
    #print (f'-> Looking for L0 files in {args.l0_dir}')
    #for l0dir in tqdm.tqdm(args.l0_dir.glob('*'), desc='Gathering filenames...'):
    #    input_fnames.extend(l0dir.glob('*.gaps')) 
    #    n_dir += 1 

    #input_fnames = sorted(input_fnames) 
    #print (f'-> Found {len(input_fnames)} L0 files in total, distributed over {n_dir} directories!') 

    #evids = []
    #limit = 5e6 
    #n     = 0
    #n_pk  = 0
    ## pickle the results so we don't overwhelm the memory
    #for fname in tqdm.tqdm(input_fnames, desc='Checking data ...'): 
    #    reader = go.io.CRReader(str(fname)) 
    #    for frame in reader:
    #        if frame.has('TelemetryEvent'):
    #            gcutime = frame.get_first_gcutime()
    #            ev = frame.get_telemetryevent('TelemetryEvent') 
    #            evids.append((frame.get_first_gcutime(), ev.event_id, ev.tof.run_id))
    #            n += 1 
    #    if n >= limit:
    #        print (f'-> Write next .pickle file ({n_pk})')
    #        with open(f'/data/stoessl/dumps2/l0-evids-{n_pk}.pickle','wb') as f_out:
    #            pickle.dump(evids, f_out) 
    #        n_pk += 1 
    #        n    = 0 
    #        evids = [] 

#pri#nt (evids) 
