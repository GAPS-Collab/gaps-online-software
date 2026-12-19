use std::{
    fs::File,
    io::{self, BufReader, Read, Seek, SeekFrom},
    path::Path,
};

use crate::prelude::{CRFrame, CRReader, Serialization};

const HEADER_LEN: u64 = 10;
const TAIL_LEN: u64 = 2;

/// Index only the outer frame envelopes. Gondola decodes each selected frame.
pub struct FrameFile {
    input: BufReader<File>,
    offsets: Vec<u64>,
    pub data_end: u64,
}

impl FrameFile {
    pub fn open(path: &Path) -> io::Result<Self> {
        let path = path.to_str().ok_or_else(|| {
            io::Error::new(io::ErrorKind::InvalidInput, "the path must be valid UTF-8")
        })?;
        let file = File::open(path)?;
        let metadata = file.metadata()?;
        if !metadata.is_file() {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "expected a single .gaps file",
            ));
        }
        let data_end = CRReader::read_summary(path)?
            .map_or(metadata.len(), |(_, footer_offset)| footer_offset);

        let mut input = BufReader::new(file);
        let mut offsets = Vec::new();
        let mut offset = 0;
        while offset < data_end {
            let mut header = [0; HEADER_LEN as usize];
            if data_end - offset < HEADER_LEN + TAIL_LEN {
                return Err(invalid_frame(offset, "truncated frame envelope"));
            }
            input.read_exact(&mut header)?;
            if header[..2] != CRFrame::HEAD.to_le_bytes() {
                return Err(invalid_frame(offset, "invalid frame signature"));
            }
            let payload_len = u64::from_le_bytes(header[2..].try_into().unwrap());
            if payload_len == 0 || payload_len > data_end - offset - HEADER_LEN - TAIL_LEN {
                return Err(invalid_frame(offset, "invalid payload length"));
            }
            offsets.push(offset);
            offset += HEADER_LEN + payload_len + TAIL_LEN;
            if offset < data_end {
                input.seek_relative((payload_len + TAIL_LEN) as i64)?;
            }
        }
        Ok(Self {
            input,
            offsets,
            data_end,
        })
    }

    pub fn len(&self) -> usize {
        self.offsets.len()
    }

    pub fn offset(&self, index: usize) -> u64 {
        self.offsets[index]
    }

    fn end_offset(&self, index: usize) -> u64 {
        self.offsets
            .get(index + 1)
            .copied()
            .unwrap_or(self.data_end)
    }

    pub fn read(&mut self, index: usize) -> io::Result<CRFrame> {
        let offset = self.offset(index);
        let end = self.end_offset(index);
        let len = usize::try_from(end - offset)
            .map_err(|_| invalid_frame(offset, "frame is too large for this platform"))?;
        self.input.seek(SeekFrom::Start(offset))?;
        let mut bytes = vec![0; len];
        self.input.read_exact(&mut bytes)?;
        let mut position = 0;
        let frame = CRFrame::from_bytestream(&bytes, &mut position)
            .map_err(|error| invalid_frame(offset, error))?;
        if position != len {
            return Err(invalid_frame(offset, "frame length changed after indexing"));
        }
        Ok(frame)
    }
}

fn invalid_frame(offset: u64, message: impl std::fmt::Display) -> io::Error {
    io::Error::new(
        io::ErrorKind::InvalidData,
        format!("Caraspace frame at byte {offset}: {message}"),
    )
}
