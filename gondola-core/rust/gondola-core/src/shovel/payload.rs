use std::{
    cell::Cell,
    fmt::Display,
    io::Read,
    panic::{self, AssertUnwindSafe, UnwindSafe},
    sync::Arc,
};

use crate::prelude::*;
use flate2::read::GzDecoder;

thread_local! {
    static INSIDE_DECODER: Cell<bool> = const { Cell::new(false) };
}

/// Suppress the panic hook only for caught decoder panics on this thread.
pub fn with_decoder_hook<T>(run: impl FnOnce() -> T + UnwindSafe) -> T {
    let previous = Arc::new(panic::take_hook());
    let forward = Arc::clone(&previous);
    panic::set_hook(Box::new(move |info| {
        if !INSIDE_DECODER.get() {
            forward(info);
        }
    }));

    let result = panic::catch_unwind(run);
    drop(panic::take_hook());
    let previous = Arc::try_unwrap(previous).unwrap_or_else(|_| unreachable!());
    panic::set_hook(previous);
    match result {
        Ok(value) => value,
        Err(panic) => panic::resume_unwind(panic),
    }
}

pub fn decode<T, E: Display>(operation: impl FnOnce() -> Result<T, E>) -> Result<T, String> {
    let was_decoding = INSIDE_DECODER.replace(true);
    let result = panic::catch_unwind(AssertUnwindSafe(operation));
    INSIDE_DECODER.set(was_decoding);
    result
        .map_err(|_| String::from("Gondola's decoder could not read this data"))?
        .map_err(|error| error.to_string())
}

pub fn telemetry(packet: &TelemetryPacket) -> Result<String, String> {
    use TelemetryPacketType as Kind;

    if packet.is_event_packet() {
        let mut event = packet.unpack::<TelemetryEvent>().map_err(error_text)?;
        event.header = packet.header;
        return Ok(event.to_string());
    }

    match packet.header.packet_type {
        Kind::Tracker => display(TrackerDAQEventPacket::from_telemetrypacket(packet)),
        Kind::SipGpsTime => display(packet.unpack::<SipTimeMoniData>()),
        Kind::SipPressure => display(packet.unpack::<SipPresMoniData>()),
        Kind::TrackerGps => display(packet.unpack::<TrackerGpsMoniData>()),
        Kind::GcuEvtBuilderStats => display(packet.unpack::<GcuEvBldStatsMoniData>()),
        Kind::WastieHK => display(packet.unpack::<WastieMoniData>()),
        Kind::MagHK => display(MagnetoMeter::from_bytestream(
            &packet.to_bytestream(),
            &mut 0,
        )),
        Kind::Ack => display(AckBfsw::from_bytestream(&packet.payload, &mut 0)),
        Kind::TrkTempLeak => {
            let mut payload = TrackerTempLeakPacket::from_bytestream(&packet.payload, &mut 0)
                .map_err(error_text)?;
            payload.telemetry_header = packet.header;
            Ok(payload.to_string())
        }
        Kind::TrackerDAQCntr | Kind::AnyTrackerHK => tracker_housekeeping(packet),
        Kind::AnyTofHK | Kind::RBWaveform => {
            let inner = TofPacket::from_bytestream(&packet.payload, &mut 0).map_err(error_text)?;
            tof(&inner)
        }
        kind => Ok(summary(kind.as_ref(), packet)),
    }
}

fn tracker_housekeeping(packet: &TelemetryPacket) -> Result<String, String> {
    let header = TrackerHeader::from_bytestream(&packet.payload, &mut 0).map_err(error_text)?;
    match header.packet_id {
        0x03 => {
            let mut payload = TrackerEventIDEchoPacket::from_bytestream(&packet.payload, &mut 0)
                .map_err(error_text)?;
            payload.telemetry_header = packet.header;
            Ok(payload.to_string())
        }
        0x09 => {
            let mut payload = TrackerDAQTempPacket::from_bytestream(&packet.payload, &mut 0)
                .map_err(error_text)?;
            payload.telemetry_header = packet.header;
            Ok(payload.to_string())
        }
        0xff => {
            let mut payload = TrackerDAQHSKPacket::from_bytestream(&packet.payload, &mut 0)
                .map_err(error_text)?;
            payload.telemetry_header = packet.header;
            Ok(payload.to_string())
        }
        id => Ok(summary(format_args!("tracker packet {id:#04x}"), header)),
    }
}

pub fn tof(packet: &TofPacket) -> Result<String, String> {
    use TofPacketType as Kind;

    fn unpack<T: TofPackable + Serialization + Display>(
        packet: &TofPacket,
    ) -> Result<String, String> {
        display(packet.unpack::<T>())
    }

    match packet.packet_type {
        Kind::TofEvent | Kind::TofEventDeprecated => unpack::<TofEvent>(packet),
        Kind::RBEvent => unpack::<RBEvent>(packet),
        Kind::RBWaveform => unpack::<RBWaveform>(packet),
        Kind::RBEventHeader => display(RBEventHeader::from_bytestream(&packet.payload, &mut 0)),
        Kind::DataSinkHB => unpack::<DataSinkHB>(packet),
        Kind::MasterTriggerHB => unpack::<MasterTriggerHB>(packet),
        Kind::EventBuilderHB => unpack::<EventBuilderHB>(packet),
        Kind::CPUMoniData => unpack::<CPUMoniData>(packet),
        Kind::MtbMoniData => unpack::<MtbMoniData>(packet),
        Kind::RBMoniData => unpack::<RBMoniData>(packet),
        Kind::PBMoniData => unpack::<PBMoniData>(packet),
        Kind::LTBMoniData => unpack::<LTBMoniData>(packet),
        Kind::PAMoniData => unpack::<PAMoniData>(packet),
        Kind::TriggerConfig => unpack::<TriggerConfig>(packet),
        Kind::RBChannelMaskConfig => unpack::<RBChannelMaskConfig>(packet),
        Kind::TofRBConfig => unpack::<TofRBConfig>(packet),
        Kind::AnalysisEngineConfig => unpack::<AnalysisEngineConfig>(packet),
        Kind::TOFEventBuilderConfig => unpack::<TOFEventBuilderConfig>(packet),
        Kind::DataPublisherConfig => unpack::<DataPublisherConfig>(packet),
        Kind::TofRunConfig => unpack::<TofRunConfig>(packet),
        Kind::PreampBiasConfig => unpack::<PreampBiasConfig>(packet),
        Kind::LTBThresholdConfig => unpack::<LTBThresholdConfig>(packet),
        Kind::TofDetectorStatus => unpack::<TofDetectorStatus>(packet),
        Kind::RBCalibration => unpack::<RBCalibrations>(packet),
        Kind::RBCalibrationFlightV => unpack::<RBCalibrationFlightV>(packet),
        Kind::RBCalibrationFlightT => unpack::<RBCalibrationFlightT>(packet),
        Kind::TofCommand => unpack::<TofCommand>(packet),
        Kind::TofResponse => unpack::<TofResponse>(packet),
        Kind::BfswAckPacket => unpack::<AckBfsw>(packet),
        Kind::PanicPacket => unpack::<PanicPacket>(packet),
        Kind::TofPulseTemplate => unpack::<TofPulseTemplate>(packet),
        Kind::LiftofSettings => liftof_settings(&packet.payload),
        kind => Ok(summary(kind.as_ref(), packet)),
    }
}

fn liftof_settings(payload: &[u8]) -> Result<String, String> {
    let mut source = String::new();
    GzDecoder::new(payload)
        .read_to_string(&mut source)
        .map_err(error_text)?;
    let settings: LiftofSettings = toml::from_str(&source).map_err(error_text)?;
    Ok(settings.to_string())
}

fn display<T: Display>(decoded: Result<T, SerializationError>) -> Result<String, String> {
    decoded.map(|value| value.to_string()).map_err(error_text)
}

fn error_text(error: impl Display) -> String {
    error.to_string()
}

fn summary(kind: impl Display, packet: impl Display) -> String {
    format!("No unpacked display available for {kind}.\n\n{packet}")
}
