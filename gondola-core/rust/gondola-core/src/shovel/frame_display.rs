use std::fmt::Display;

use crate::prelude::{
    CRFileSummary, CRFrame, CRFrameHeader, CRFrameObjectType, Frameable, McEvent, Serialization,
    SerializationError, TelemetryPacket, TofPacket,
};
use ratatui::{
    style::{Color, Stylize},
    text::{Line, Text},
    widgets::{Paragraph, Wrap},
};

use super::payload;

pub struct FrameObject {
    pub name: String,
    kind: CRFrameObjectType,
    preview: Text<'static>,
}

impl FrameObject {
    pub fn unpack(&self, frame: &CRFrame) -> Text<'static> {
        let unpacked = payload::decode(|| match self.kind {
            CRFrameObjectType::TelemetryPacket => {
                let packet = frame
                    .get::<TelemetryPacket>(&self.name)
                    .map_err(|e| e.to_string())?;
                payload::telemetry(&packet)
            }
            CRFrameObjectType::TofPacket => {
                let packet = frame
                    .get::<TofPacket>(&self.name)
                    .map_err(|e| e.to_string())?;
                payload::tof(&packet)
            }
            _ => preview(frame, &self.name, self.kind).map_err(|e| e.to_string()),
        });
        display_result(unpacked)
    }
}

pub fn objects(frame: &CRFrame) -> Vec<FrameObject> {
    let mut entries: Vec<_> = frame.index.iter().collect();
    entries.sort_unstable_by_key(|(name, (offset, _))| (*offset, *name));
    entries
        .into_iter()
        .map(|(name, (_, kind))| FrameObject {
            name: name.clone(),
            kind: *kind,
            preview: display_result(payload::decode(|| preview(frame, name, *kind))),
        })
        .collect()
}

pub fn render(
    objects: &[FrameObject],
    selected: usize,
    follow_selection: bool,
    width: u16,
) -> (Text<'_>, Option<usize>) {
    let mut lines = Vec::new();
    let mut selected_row = None;
    for (index, object) in objects.iter().enumerate() {
        if !lines.is_empty() {
            lines.push(Line::default());
        }
        let heading = format!("{}  [{}]", one_line(&object.name), object.kind,);
        let label = if index == selected {
            if follow_selection {
                selected_row = Some(
                    Paragraph::new(Text::from(lines.clone()))
                        .wrap(Wrap { trim: false })
                        .line_count(width),
                );
            }
            Line::from(format!("› {heading} "))
                .fg(Color::Black)
                .bg(Color::Cyan)
                .bold()
        } else {
            Line::from(format!("  {heading}")).cyan().bold()
        };
        lines.push(label);
        lines.extend(object.preview.lines.iter().cloned());
    }
    (Text::from(lines), selected_row)
}

fn preview(
    frame: &CRFrame,
    name: &str,
    kind: CRFrameObjectType,
) -> Result<String, SerializationError> {
    fn display<T: Frameable + Serialization + Display>(
        frame: &CRFrame,
        name: &str,
    ) -> Result<String, SerializationError> {
        frame.get::<T>(name).map(|value| value.to_string())
    }

    match kind {
        CRFrameObjectType::CRFrameHeader => display::<CRFrameHeader>(frame, name),
        CRFrameObjectType::TofPacket => display::<TofPacket>(frame, name),
        CRFrameObjectType::TelemetryPacket => display::<TelemetryPacket>(frame, name),
        CRFrameObjectType::McTree => display::<McEvent>(frame, name),
        CRFrameObjectType::CRFileSummary => display::<CRFileSummary>(frame, name),
        CRFrameObjectType::Unknown => {
            let object = frame.get_fobject(name)?;
            // The library's preview reads the first and last four payload bytes.
            if object.payload.len() >= 4 {
                Ok(object.to_string())
            } else {
                Ok(format!("Payload size: {} bytes", object.payload.len()))
            }
        }
    }
}

fn display_result(result: Result<String, String>) -> Text<'static> {
    match result {
        Ok(body) => Text::from(
            body.lines()
                .map(|line| Line::from(one_line(line)))
                .collect::<Vec<_>>(),
        ),
        Err(error) => {
            Text::from(Line::from(format!("Cannot decode object: {}", one_line(&error))).red())
        }
    }
}

pub fn one_line(value: &str) -> String {
    value
        .chars()
        .map(|c| if c.is_control() { ' ' } else { c })
        .collect()
}
