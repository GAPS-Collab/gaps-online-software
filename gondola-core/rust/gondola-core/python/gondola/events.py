"""
Every possible event type in GAPS which is relevant for 
"online" analysis
"""

from . import _gondola_core 

TofHit                           =  _gondola_core.events.TofHit             
TofHit.__module__                = __name__
TofHit.__name__                  = 'TofHit'


TrackerHit                       =  _gondola_core.events.TrackerHit         
TrackerHit.__module__            = __name__ 
TrackerHit.__name__              = 'TrackerHit'
RBEventHeader                    =  _gondola_core.events.RBEventHeader      
RBEventHeader.__module__         = __name__ 
RBEventHeader.__name__           = 'RBEventHeader' 
RBEvent                          =  _gondola_core.events.RBEvent    
RBEvent.__module__               = __name__ 
RBEvent.__name__                 = 'RBEvent'
RBWaveform                       =  _gondola_core.events.RBWaveform    
RBWaveform.__module__            = __name__
RBWaveform.__name__              = 'RBWaveform'

TofEvent                         =  _gondola_core.events.TofEvent           
TofEvent.__module__              = __name__ 
TofEvent.__name__                = 'TofEvent' 
TelemetryEvent                   =  _gondola_core.events.TelemetryEvent     
TelemetryEvent.__module__        = __name__ 
TelemetryEvent.__name__          = 'TelemetryEvent' 
TrackerDAQEvent                  = _gondola_core.events.TrackerDAQEvent 
TrackerDAQEvent.__module__       = __name__ 
TrackerDAQEvent.__name__         = 'TrackerDAQEvent' 
TrackerDAQEventPacket            = _gondola_core.events.TrackerDAQEventPacket
TrackerDAQEventPacket.__module__ = __name__ 
TrackerDAQEventPacket.__name__   = 'TrackerDAQEventPacket'

McEvent                          = _gondola_core.events.McEvent 
McEvent.__module__               = __name__ 
McEvent.__name__                 = 'McEvent' 

McHit                            = _gondola_core.events.McHit 
McHit.__module__                 = __name__ 
McHit.__name__                   = 'McHit'

# functions 
strip_id                  =  _gondola_core.events.strip_id           
strip_id.__module__       = __name__

# enums
EventQuality              =  _gondola_core.events.EventQuality       
EventQuality.__module__   = __name__ 
TriggerType               =  _gondola_core.events.TriggerType        
TriggerType.__module__    = __name__ 
LTBThreshold              =  _gondola_core.events.LTBThreshold       
LTBThreshold.__module__   = __name__ 
EventStatus               =  _gondola_core.events.EventStatus        
EventStatus.__module__    = __name__
DataType                  =  _gondola_core.events.DataType           
DataType.__module__       = __name__

# python-side additions to TofHit

import json as _json
from pathlib import Path as _Path
import numpy as _np

SAT_MV        = 740.0   # an end counts as saturated from this onboard peak on
SAT_X_MAX_CM  = 90.0    # the model is valid for |x| < 90 cm from the paddle centre
SAT_Y_MAX_MV  = 3000.0  # predictions are capped here: the bench truth (LG copy) saturates at 3101 mV
SAT_MODEL_DIR = _Path(__file__).resolve().parent / 'resources' / 'sat_pulse_corrector' / 'v2'
# training maximum of the end-A TOTs [ns]; above it the model extrapolates unchecked
_SAT_TOT_MAX  = {'ob_tot725_A' : 56.28125, 'ob_tot550_A' : 61.125}
_SAT_TRANSFORMS = {
    'ob_tot725_A'         : ('ob_tot725_A', lambda v : v),
    'ob_tot550_A'         : ('ob_tot550_A', lambda v : v),
    'ob_rs550_A (NaN->0)' : ('ob_rs550_A' , lambda v : _np.nan_to_num(v, nan=0.0)),
    'ob_rs725_A (NaN->0)' : ('ob_rs725_A' , lambda v : _np.nan_to_num(v, nan=0.0)),
    'x_ob'                : ('x_ob'       , lambda v : v),
    'ln ob_q_A'           : ('ob_q_A'     , _np.log),
    'ln ob_q_B'           : ('ob_q_B'     , _np.log),
    'ob_pedrms_A'         : ('ob_pedrms_A', lambda v : v),
}
_sat_model = None

def load_sat_corrector():
    """
    Load the saturated pulse corrector (lightgbm booster + feature
    order) once; 
    # Returns:
        tuple (booster, feature names) 
    """
    global _sat_model
    if _sat_model is None:
        try:
            import lightgbm as lgb
        except ImportError as err:
            raise ImportError('TofHit.sat_corrected_peaks needs lightgbm (pip install lightgbm==4.7.0)') from err
        booster = lgb.Booster(model_file=str(SAT_MODEL_DIR / 'model.txt'))
        names   = _json.loads((SAT_MODEL_DIR / 'features.json').read_text())
        assert booster.num_feature() == len(names), (SAT_MODEL_DIR, names)
        _sat_model = (booster, names)
    return _sat_model

def _tofhit_sat_corrected_peaks(self):
    """
    bdt verison
    # Returns:
        [peak_a, peak_b] in mV
    """
    peaks = [self.peak_a, self.peak_b]
    if max(peaks) < SAT_MV:
        return peaks
    booster, names = load_sat_corrector()
    x = (self.pos - self.paddle_len/2)/10   # cm from the paddle centre, positive away from A
    for i, (a, b, x_ob) in enumerate((('a', 'b', x), ('b', 'a', -x))):
        g  = lambda name, end : getattr(self, f'{name}_{end}')
        if g('peak', a) < SAT_MV:
            continue
        ob = {'ob_tot550_A' : g('TOT_low', a)     , 'ob_tot725_A' : g('TOT_high', a),
              'ob_rs550_A'  : g('TOT_slp_low', a) , 'ob_rs725_A'  : g('TOT_slp_high', a),
              'ob_pedrms_A' : g('baseline', a + '_rms'),
              'ob_q_A'      : g('charge', a)      , 'ob_q_B'      : g('charge', b),
              'x_ob'        : x_ob}
        valid = abs(x_ob) < SAT_X_MAX_CM and ob['ob_q_A'] > 0 and ob['ob_q_B'] > 0 and g('peak', b) > 0 \
                and all(ob[k] <= m for k, m in _SAT_TOT_MAX.items())
        if valid:
            row = _np.array([[_SAT_TRANSFORMS[n][1](float(ob[_SAT_TRANSFORMS[n][0]])) for n in names]])
            peaks[i] = min(float(_np.exp(booster.predict(row))[0]), SAT_Y_MAX_MV)
    return peaks

TofHit.sat_corrected_peaks = _tofhit_sat_corrected_peaks

# Simple saturation correction (2025 linear fit):
SIMPLE_2025 = {'near'   : (12.2485, 1.01828 , 467.976),
               'middle' : (7.86162, 1.15745 , 484.273),
               'far'    : (3.0275 , 0.610848, 569.51 )}
SIMPLE_W_OFFSET_NS = 1.07
SIMPLE_RS_SCALE    = 1.18

def _tofhit_simple_corrected_peaks(self):
    """
    simple version
    # Returns:
        [peak_a, peak_b] in mV
    """
    peaks = [self.peak_a, self.peak_b]
    if max(peaks) < SAT_MV:
        return peaks
    x = (self.pos - self.paddle_len/2)/10   # cm from the paddle centre, positive away from A
    for i, (a, b, x_ob) in enumerate((('a', 'b', x), ('b', 'a', -x))):
        g  = lambda name, end : getattr(self, f'{name}_{end}')
        width, rs = g('TOT_low', a) + SIMPLE_W_OFFSET_NS, SIMPLE_RS_SCALE*g('TOT_slp_low', a)
        valid = g('peak', a) >= SAT_MV and abs(x_ob) < SAT_X_MAX_CM \
                and g('charge', a) > 0 and g('charge', b) > 0 and g('peak', b) > 0 \
                and g('TOT_low', a) > 0 and g('TOT_slp_low', a) > 0
        if valid:
            region = 'near' if x_ob < -30 else ('far' if x_ob > 30 else 'middle')
            ws, rss, c = SIMPLE_2025[region]
            peaks[i] = float(ws*width + rss*rs + c)
    return peaks

TofHit.simple_corrected_peaks = _tofhit_simple_corrected_peaks