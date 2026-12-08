#! /usr/bin/env python 

"""
Fill a previously bootstrapped L0 skeleton/carapace with data ("hydrating")
"""

import gondola as go 
from pathlib import Path
import shutil


# check gondola version
GON_VERSION_REQUIRED = '0.12.37' 
if not go.version_at_least(GON_VERSION_REQUIRED):
    print(f'ERROR - got version {go.get_version()} but need version {GON_VERSION_REQUIRED}')
    raise ImportError("gondola needs to be at least version {GON_VERSION_REQUIRED}!")

#----------------------------------------------------

def sort_events_in_crfiles(run_id,\
                           file_events,\
                           cfiles_dict,\
                           data_source,\
                           tmp_outdir,\
                           tracker_cali_tws = None,\
                           clean_files = False,
                           packet_name = None,
                           move_after_output = True):
    """
    After extracting the events from the telemetry files and sorting them into subruns, 
    open each crfile for each subrun and sort the extracted event packets in the respective 
    frames
    
    # Arguments: 

    # Keyword Arguments:
 
    """
    # only needed for the RBWaveform case, but since it is only used once, it is not a time 
    # critical issue 
    rbwfmap_all = go.db.TofPaddle.all_as_dict() 
    rbwfmap = dict()
    for k in rbwfmap_all:
        rb_id = rbwfmap_all[k].rb_id
        if not rb_id in rbwfmap:
            rbwfmap[rb_id] = {rbwfmap_all[k].rb_chA : rbwfmap_all[k].paddle_id,
                              rbwfmap_all[k].rb_chB : rbwfmap_all[k].paddle_id} 
        else:
            rbwfmap[rb_id][rbwfmap_all[k].rb_chA] = rbwfmap_all[k].paddle_id
            rbwfmap[rb_id][rbwfmap_all[k].rb_chB] = rbwfmap_all[k].paddle_id
    keys = sorted([k for k in file_events.keys()]) 
    subruns      = {}
    subrun_evids = {}
    # sort events by subruns 
    for evid in keys:    
        # figure out subrun id 
        # randomly support whatever number of events
        if evid/14000 in [int(k) for k in range(1,2048)]:
            subrun_id = int(evid/14000) - 1 # this is more clear by example. E.g. when we have subrun 0, 
                                            # the last event is 14000. But 14000/14000 is 1, so it would 
                                            # end up in this subrun, but it does not have a frame for it, 
                                            # so we would miss it. It is literally just a stupid n-1 thing 
        else:
            subrun_id = int(evid/14000) # convention - 13999 events/file,  so that each file starts with 1
                                       # + n*14000
        #print (subrun_id) 
        if subrun_id in subruns:
            if evid in subruns[subrun_id]:
                duplicate_evids += 1
            subruns[subrun_id][evid] = file_events[evid]
            #subruns[subrun_id][evid] = file_events.pop(evid)
        else:
            subruns[subrun_id] = {evid : file_events[evid]} 
            #subruns[subrun_id] = {evid : file_events.pop(evid)}
        if not subrun_id in n_sorted_packets_all:
            n_sorted_packets_all[subrun_id] = 0
    #if subruns:
    #    for k in subruns.keys():
    #        print (subruns[k].keys())
    #    raise
    all_subruns.extend(subruns.keys()) 
    print (f'-> Found the following subruns in this file {[k for k in subruns.keys()]}')

    # check if we have Tof or TelemetryPackets 
    is_tof = False 
    if subruns:
        for k in subruns:
            if len(subruns[k]):
                evid = [j for j in subruns[k].keys()][0]
                pk = subruns[k][evid] 
                #print (pk)
                #print (type(pk))
                #print (pk.event_id)
                #raise
                if isinstance(pk, go.packets.TofPacket):
                    is_tof = True 
    if is_tof:
        print('-> Will add TOF packets!') 
    


    for s in subruns:
        print (f'-> Dealing with subrun {s}')
        n_packets_in_frame = 0
        if not s in cfiles_dict:
            print (f"-> [WARNING] - we don't have a caraspace file for subrun {s}! Skipping!")
            continue
        reader = go.io.CRReader(cfiles_dict[s]) 
        ts     = go.io.get_rundata_from_file(cfiles_dict[s])['utctime']
        writer = go.io.CRWriter(str(tmp_outdir), run_id, subrun_id = s, timestamp = ts, delete_if_exist = True)
        print (f'-> Got reader with file {reader.current_filename}') 
        print (f'-> Got reader with summary {reader.summary}')
        for frame in reader:
            if clean_files: # this branch can be used to restore an incorrect merge
                            # and restore empty frames with only the header
                header = frame.header
                header.add_datasource(data_source) 
                new_frame = go.io.CRFrame() 
                new_frame.put_header(header)
                writer.add_frame(new_frame)
                continue
            idx = frame.header.event_id
            # create a copy of the frame
            if idx in subruns[s]:
                header    = frame.header
                new_frame = frame.delete('header')
                pack      = subruns[s][idx] 
                # re-use the old header, since it has the event/frame id 
                # meta information we want to keep
                header.add_datasource(data_source) 
                if not is_tof:
                    if tracker_cali_tws is not None:
                        # FIXME - this needs a safeguard
                        if go.db.is_in_tracker_cali_window(pack.gcutime,tracker_cali_tws):
                            header.frame_type = go.io.CRFrameType.Calibration
                        else:
                            header.frame_type = go.io.CRFrameType.Physics
                new_frame.put_header(header)
                #print (pack)
                if is_tof:
                    if pack.packet_type == go.packets.TofPacketType.RBWaveform:
                        # do a bit more gymnasticas and identfify the paddle 
                        rbwf = go.events.RBWaveform.from_tofpacket(pack) 
                        if rbwf.paddle_id == 0: 
                            # this version of the packet does not store the paddle id 
                            #print (rbwf.rb_id) 
                            #print (rbwf.rb_channel_a) 
                            #print (min(rbwfmap[rbwf.rb_id].keys()))
                            #print ([k for k in rbwfmap[rbwf.rb_id].keys()])
                            #print (rbwfmap)
                            #print (len(rbwfmap))
                            all_pids = []
                            for k in sorted(rbwfmap):
                                print (rbwfmap[k])
                                all_pids.extend(rbwfmap[k].values()) 
                            #print (len(all_pids))
                            #print (rbwfmap[rbwf.rb_id])
                            #print (rbwf.rb_channel_a)
                            #print (rbwf.rb_channel_b)
                            #print (rbwf)
                            paddle_id = rbwfmap[rbwf.rb_id][rbwf.rb_channel_a + 1]  
                        else:
                            paddle_id = rbwf.paddle_id 
                        new_frame.put_tofpacket(pack, name=f'{packet_name}_pid{paddle_id}')
                    else:
                        new_frame.put_tofpacket(pack, name=packet_name)
                else:
                    new_frame.put_telemetrypacket(pack, name=packet_name)
                #print (new_frame)
                #raise
                n_packets_in_frame += 1
                writer.add_frame(new_frame) 
            else: # maybe in the frame is already a packet, so we should just 
                  # pass it on  
                writer.add_frame(frame)
        n_sorted_packets_all[s] += n_packets_in_frame
        print(f'-> We took care of {n_packets_in_frame} of 14000 packets!')
        current_fname = writer.current_filename
        orig_fname    = str(Path(run_dir)/Path(current_fname).name) 
        writer.close()
        del reader
        if move_after_output:
            print (f'-> Moving file {current_fname} -> {orig_fname}') 
            print ('-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --')
            # after this, we have to copy the file back and overwrite the 
            # original, so that it can be picked up again 
            shutil.move(current_fname, orig_fname) 
    # print summary 
    all_events_sorted_success = 0 
    for k in n_sorted_packets_all:
        all_events_sorted_success += n_sorted_packets_all[k]
    print ('== == == == == == == == == == == == == == == == == == == == == == == == == ==')
    print (f'=> All in all, we took care of {all_events_sorted_success} of {n_events_all} events!')
    print (f'=> Missing events from .meta.toml : {run_meta.missing_evids}') 
    print (f'=> {run_meta}')

if __name__ == '__main__':
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--l0-dir', default=Path('/data/stoessl/datasets/gaps/2025/flight/L0/'),\
                        help='Directory with bootstrapped l0 structure, one directory per run',
                        type=Path,
                        )
    parser.add_argument('-i','--input-dir', default=Path('/data1/nextcloud/cra_data/data/binaries_berkeley/starlink'),\
                        help='A directory with either TOF or .bin files',\
                        type=Path,
                        )
    parser.add_argument('-o','--output-dir', default=None,\
                        help='A directory for a full copy of the output. If None given, overwrite the files adding new information.',\
                        type=Path,
                        )
    parser.add_argument('-r','--run-id', default=10420,\
                        help='Process data for run with id --run-id. The directory/skeleton structure for this run needs to be created already. Add then data from either the gcu disks, telemetry, the aux gcu disks or the TOF CPU.',\
                        type=int,
                        )
    parser.add_argument('--data-source', default='auxgcu',\
                        help='There are 3 options "gcu", "auxgcu", "telemetry" or "tof", indiciating the machine the data has been pulled off',\
                        type=str,
                        )
    parser.add_argument('--clean-files', default=False,\
                        action='store_true',\
                        help='Remove everything from the frames besides the header. This basically restores the skeleton',\
                        )
    parser.add_argument('--rb-waveform', default=False,\
                        action='store_true',\
                        help='Get "RBWaveform" type packages (from telemetry/gcu disk data) and add them to the L0files. Expect something like 1/1000 events with RBWaveform data for GAPSI',\
                        )
    args     = parser.parse_args()

    # we can mark the tracker calibration times in the frames. This will mostly work automatically 
    tcw = go.db.TrackerCaliTimeWindow.all()
    if not tcw:
        raise ValueError("Not able to get tracker cali time windows from db!")
    
    if args.rb_waveform and args.data_source == 'tof':
        raise ValueError("Tof disk data won't contain standalone 'RBWaveform' packets!")    

    if args.data_source not in ['gcu', 'auxgcu', 'tof', 'telemetry']:
        raise ValueError(f"Data source has to be either 'gcu', 'auxgcu', 'telemetry' or 'tof'. '{args.data_source}' is not a viable option!")
    if args.clean_files:
        print ('[WARNING] - will cleen the files and remove everything besides the header!') 
        print ('[WARNING] - this will ignore --data-source and remove everything!') 
        args.data_source = 'gcu' # the removal path is in the gcu branch of this script
    data_source = go.io.GapsDataSource.Unknown
    match args.data_source:
        case 'gcu':
            data_source = go.io.GapsDataSource.GCU 
        case 'auxgcu':
            data_source = go.io.GapsDataSource.AUXGCU 
        case 'tof':
            data_source = go.io.GapsDataSource.TOFCPU 
        case 'telemetry':
            data_source = go.io.GapsDataSource.TELEMETRY
        case _:
            pass # dead case, already excluded earlier

    run_id   = args.run_id
    l0_dir   = str(args.l0_dir)
    # test for gcu
    if args.data_source == 'gcu':
        tel_dir  = '/data1/nextcloud/cra_data/data/binaries_berkeley/gcu_2_gcupool/'
    # test for auxgcu    
    if args.data_source == 'auxgcu':
        tel_dir  = '/data1/nextcloud/cra_data/data/binaries_berkeley/aux_gcu_2_backup_data/' 
    if args.data_source == 'tof':
        tof_dir  = '/data1/nextcloud/cra_data/data/2025/tof/flight_uncompressed/' 
    if args.data_source == 'telemetry':
        tel_dir  = '/data1/nextcloud/cra_data/data/binaries_berkeley/starlink/'
    run_dir  = f'{l0_dir}/{run_id}'
    run_meta = f'{run_dir}/run{run_id}.meta.toml'
    cfiles   = go.io.CRReader(run_dir) 
    # sort crfiles by subrun 
    cfiles_dict = {} 
    for f in cfiles.filenames:
        rundata = go.io.get_rundata_from_file(f)
        sr      = int(rundata['subrun'])
        cfiles_dict[sr] = f 
    run_meta = go.run.RunMeta.load(run_meta)
    print (run_meta) 
    tmp_outdir = Path(run_dir) / 'tmp' 
    tmp_outdir.mkdir(parents=True, exist_ok=True) 
   
    all_subruns = []
    # for each file, we load all events in data and then sort it 
    n_events_all = 0
    n_sorted_packets_all = {}
    if data_source == go.io.GapsDataSource.GCU or \
        data_source == go.io.GapsDataSource.AUXGCU or \
        data_source == go.io.GapsDataSource.TELEMETRY: 
        safeguard = 1 # in seconds 
        if data_source == go.io.GapsDataSource.AUXGCU:
            safeguard = 120    
        telemetry_files = go.io.grace_get_telemetry_binaries(run_meta.start_gcu_time - safeguard,\
                                                          run_meta.stop_gcu_time + safeguard,\
                                                          data_dir=tel_dir) 

    # in case we add telemetry files 
    if data_source == go.io.GapsDataSource.GCU or data_source == go.io.GapsDataSource.TELEMETRY:
        # ----
        # debug (deleteme) 
        #evids = []
        #for tf in telemetry_files:
        #    reader= go.io.TelemetryPacketReader(tf) 
        #    for pack in reader: 
        #        if pack.is_event_packet:
        #            if pack.packet_type == go.packets.TelemetryPacketType.NoTofDataEvent:
        #                continue
        #            if pack.run_id != run_id:
        #                continue
        #            evids.append(pack.event_id) 
        #evids = [k for k in sorted(evids)]
        #print (evids[0]) 
        #for j,k in enumerate(evids[1:]):
        #    if k -1 != evids[j]:
        #        print (j,k, evids[j]) 
        #        #break
        #raise             
        # ----
        duplicate_evids = 0
        is_in_run = False 
        for tf in telemetry_files:
            n_no_tof_data = 0
            file_events = dict()
            treader     = go.io.TelemetryPacketReader(tf) 
            for pack in treader:
                # we have to deal with events without TOF later, these can only be recovered 
                # in case we have TOF data on disk
                if pack.packet_type == go.packets.TelemetryPacketType.NoTofDataEvent:
                    n_no_tof_data += 1
                    continue
                if args.rb_waveform:
                    if pack.packet_type == go.packets.TelemetryPacketType.RBWaveform:
                        if not is_in_run:
                            continue # Hobo method to select only events associated with this run
                                     # Since RBWaveform gets sent at such lower frequnecy, it might 
                                     # be good enough.
                        #FIXME 
                        tpack = go.packets.TofPacket.from_bytestream(pack.payload, 0) 
                        file_events[tpack.event_id] = tpack 
                        n_events_all += 1
                        #print (tpack)
                        #print (tpack.event_id)
                        #rbwf  = go.events.RBWaveform.from_tofpacket(tpack) 
                        #print (rbwf) 
                        #raise 
                if pack.is_event_packet:
                    #ev = go.events.TelemetryEvent.from_telemetrypacket(pack) 
                    try:
                        if pack.run_id != run_meta.run_id:
                            is_in_run = False 
                            continue 
                    except ValueError:
                        print (pack) 
                        raise
                    is_in_run = True 
                    if args.rb_waveform:
                        continue
                    #ev = go.events.TelemetryEvent.from_telemetrypacket(pack) 
                    #if ev.event_id != pack.event_id:
                    #    print (ev.event_id, pack.event_id) 
                    #    raise
                    file_events[pack.event_id] = pack 
                    n_events_all += 1
            print (f'-> Cached {len(file_events)} events for file {tf}. {n_no_tof_data} events had a missing TOF packet') 
            packet_name       = None
            move_after_output = True
            if args.rb_waveform:
                packet_name = 'TofPacket.RBWaveform'
            if args.output_dir is not None:
                tmp_outdir        = args.output_dir 
                move_after_output = False
            sort_events_in_crfiles(run_id,\
                                   file_events,\
                                   cfiles_dict,\
                                   data_source,\
                                   tmp_outdir,\
                                   tracker_cali_tws = tcw,\
                                   clean_files = args.clean_files,
                                   packet_name = packet_name, 
                                   move_after_output = move_after_output)
    
    # -------------------------------------------------
    # AUXGCU - add additional tracker packets.
    #        - this will include wastie hits 
    elif data_source == go.io.GapsDataSource.AUXGCU:
        allowed_gcu_time_interval = 60
        for tf in telemetry_files:
            file_events = dict()
            treader     = go.io.TelemetryPacketReader(tf) 
            for pack in treader:
                # we have to deal with events without TOF later, these can only be recovered 
                # in case we have TOF data on disk
                if pack.gcutime < run_meta.start_gcu_time - allowed_gcu_time_interval:
                    continue 
                if pack.gcutime > run_meta.stop_gcu_time  + allowed_gcu_time_interval:
                    continue
                if pack.packet_type == go.packets.TelemetryPacketType.Tracker:
                    ev = go.events.TrackerDAQEventPacket.from_telemetrypacket(pack)
                    evids = ev.event_ids 
                    for eid in evids:
                        sub_event = ev.get_event_for_evid(eid) 
                        if eid in file_events:
                            file_events[eid].add_event(sub_event)
                        else:
                            new_pack      = ev.emit_empty()
                            new_pack.add_event(sub_event)
                            file_events[eid] = new_pack
            # before we proceed, we have to repack all the packtes
            # this is only necessary for the tracker packets 80, since 
            # we had to re-assemble them
            fevents = dict() 
            for k in file_events:
                fevents[k] = file_events[k].pack() 
            file_events = fevents
            print (f'-> Got {len(file_events)} events for {tf}')
            sort_events_in_crfiles(run_id,\
                                   file_events,\
                                   cfiles_dict,\
                                   data_source,\
                                   tmp_outdir,\
                                   tracker_cali_tws = tcw,\
                                   clean_files = args.clean_files,
                                   packet_name = 'TelemetryPacketType.Tracker.AUXGCU')
    # -------------------------------------------
    # TOF - adds tof data from disk
    elif data_source == go.io.GapsDataSource.TOFCPU:
        temp_reader = go.io.TofPacketReader(f'{tof_dir}/{run_id}') 
        # this is a properly sorted list
        tof_files   = temp_reader.filenames[:10] 
        #tof_files   = sorted([str(k) for k in Path(f'{tof_dir}/{run_id}').glob('*.tof.gaps')])
        for tf in tof_files:
            file_events = dict()
            treader     = go.io.TofPacketReader(tf) 
            for pack in treader:
                # ignore all monitoring data 
                if pack.packet_type == go.packets.TofPacketType.TofEvent:
                    file_events[pack.event_id] = pack  
            print (f'-> Got {len(file_events)} events for {tf}')
        sort_events_in_crfiles(run_id,\
                               file_events,\
                               cfiles_dict,\
                               data_source,\
                               tmp_outdir,\
                               tracker_cali_tws = tcw,\
                               clean_files = args.clean_files,
                               packet_name = 'TofPacket.TofEvent')
