mod frame_display;
mod frame_file;
mod frame_strip;
mod payload;

use std::{
    io::{self, IsTerminal},
    path::Path,
    sync::Mutex,
};

use crate::prelude::CRFrame;
use crossterm::{
    cursor::Show,
    event::{self, Event, KeyCode, KeyEvent, KeyEventKind, KeyModifiers},
    execute,
    terminal::{self, EnterAlternateScreen, LeaveAlternateScreen},
};
use ratatui::{
    Frame, Terminal,
    backend::CrosstermBackend,
    layout::{Constraint, Layout, Margin, Rect},
    style::{Color, Stylize},
    text::{Line, Text},
    widgets::{Block, Clear, Paragraph, Wrap},
};

use frame_file::FrameFile;

pub const CONTROLS: &str =
    "←/→ Frame  Tab/⇧Tab Select  e Unpack  ↑/↓ Scroll  PgUp/PgDn Page  g Go to  q Quit";

static TERMINAL_LOCK: Mutex<()> = Mutex::new(());

/// Browse a single Caraspace file in the current terminal.
pub fn run(path: &Path) -> io::Result<()> {
    if !io::stdin().is_terminal() || !io::stdout().is_terminal() {
        return Err(io::Error::other("an interactive terminal is required"));
    }
    let _terminal_lock = TERMINAL_LOCK
        .try_lock()
        .map_err(|_| io::Error::other("the GAPS terminal viewer is already in use"))?;

    payload::with_decoder_hook(|| {
        let file = payload::decode(|| FrameFile::open(path))
            .map_err(|error| io::Error::other(format!("{}: {error}", path.display())))?;
        let _screen = TerminalMode::enter()?;
        let mut terminal = Terminal::new(CrosstermBackend::new(io::stdout()))?;
        let mut viewer = Viewer::new(path, file);
        loop {
            terminal.draw(|frame| viewer.draw(frame))?;
            if let Event::Key(key) = event::read()?
                && key.kind != KeyEventKind::Release
                && viewer.handle_key(key)
            {
                return Ok(());
            }
        }
    })
}

#[cfg(feature = "pybindings")]
#[pyo3::pyfunction(name = "_run_gaps_shovel")]
pub(crate) fn run_py(py: pyo3::Python<'_>, path: std::path::PathBuf) -> pyo3::PyResult<()> {
    py.detach(move || run(&path))?;
    Ok(())
}

struct TerminalMode;

impl TerminalMode {
    fn enter() -> io::Result<Self> {
        terminal::enable_raw_mode()?;
        let mode = Self;
        execute!(io::stdout(), EnterAlternateScreen)?;
        Ok(mode)
    }
}

impl Drop for TerminalMode {
    fn drop(&mut self) {
        let _ = terminal::disable_raw_mode();
        let _ = execute!(io::stdout(), LeaveAlternateScreen, Show);
    }
}

struct Viewer {
    title: String,
    file: FrameFile,
    current: usize,
    frame: Result<CRFrame, String>,
    objects: Vec<frame_display::FrameObject>,
    selected: usize,
    reveal_selection: bool,
    scroll: Scroll,
    popup: Option<ObjectPopup>,
    jump: Option<String>,
    message: Option<String>,
}

impl Viewer {
    fn new(path: &Path, file: FrameFile) -> Self {
        let name = path
            .file_name()
            .unwrap_or(path.as_os_str())
            .to_string_lossy();
        let mut viewer = Self {
            title: format!(" {} ", frame_display::one_line(&name)),
            file,
            current: 0,
            frame: Err(String::from("This file contains no frames.")),
            objects: Vec::new(),
            selected: 0,
            reveal_selection: false,
            scroll: Scroll::default(),
            popup: None,
            jump: None,
            message: None,
        };
        if viewer.file.len() > 0 {
            viewer.show_frame(0);
        }
        viewer
    }

    fn show_frame(&mut self, index: usize) {
        self.current = index;
        self.selected = 0;
        self.reveal_selection = false;
        self.scroll = Scroll::default();
        self.frame = payload::decode(|| self.file.read(index))
            .map_err(|error| format!("Cannot read frame: {error}"));
        self.objects = self
            .frame
            .as_ref()
            .map(frame_display::objects)
            .unwrap_or_default();
    }

    fn select(&mut self, backwards: bool) {
        if self.objects.is_empty() {
            return;
        }
        self.selected = if backwards {
            (self.selected + self.objects.len() - 1) % self.objects.len()
        } else {
            (self.selected + 1) % self.objects.len()
        };
        self.reveal_selection = true;
    }

    fn open_selected(&mut self) {
        if let (Ok(frame), Some(object)) = (&self.frame, self.objects.get(self.selected)) {
            self.popup = Some(ObjectPopup {
                title: format!(" Unpacked · {} ", frame_display::one_line(&object.name)),
                content: object.unpack(frame),
                scroll: Scroll::default(),
            });
        }
    }

    fn handle_key(&mut self, key: KeyEvent) -> bool {
        if key.code == KeyCode::Char('c') && key.modifiers.contains(KeyModifiers::CONTROL) {
            return true;
        }
        self.message = None;
        if let Some(popup) = &mut self.popup {
            match key.code {
                KeyCode::Esc | KeyCode::Char('q' | 'e') => self.popup = None,
                KeyCode::Home => popup.scroll.row = 0,
                KeyCode::End => popup.scroll.row = u16::MAX,
                code => {
                    popup.scroll.handle_key(code);
                }
            }
            return false;
        }
        if let Some(input) = &mut self.jump {
            match key.code {
                KeyCode::Esc => self.jump = None,
                KeyCode::Backspace => {
                    input.pop();
                }
                KeyCode::Char(digit) if digit.is_ascii_digit() && input.len() < 20 => {
                    input.push(digit);
                }
                KeyCode::Enter => {
                    let number = input.parse::<usize>().ok();
                    self.jump = None;
                    if let Some(n) = number.filter(|n| (1..=self.file.len()).contains(n)) {
                        self.show_frame(n - 1);
                    } else {
                        self.message = Some(format!(
                            "Enter a frame number from 1 to {}.",
                            self.file.len()
                        ));
                    }
                }
                _ => {}
            }
            return false;
        }

        if self.scroll.handle_key(key.code) {
            return false;
        }
        let last = self.file.len().saturating_sub(1);
        let next = match key.code {
            KeyCode::Char('q') | KeyCode::Esc => return true,
            KeyCode::Left => self.current.saturating_sub(1),
            KeyCode::Right => (self.current + 1).min(last),
            KeyCode::Home => 0,
            KeyCode::End => last,
            KeyCode::Tab | KeyCode::BackTab => {
                self.select(
                    key.code == KeyCode::BackTab || key.modifiers.contains(KeyModifiers::SHIFT),
                );
                return false;
            }
            KeyCode::Char('e') | KeyCode::Enter => {
                self.open_selected();
                return false;
            }
            KeyCode::Char('g') if self.file.len() > 0 => {
                self.jump = Some(String::new());
                return false;
            }
            _ => return false,
        };
        if next != self.current {
            self.show_frame(next);
        }
        false
    }

    fn draw(&mut self, frame: &mut Frame<'_>) {
        let [body, status, ruler, strip, help] = Layout::vertical([
            Constraint::Min(0),
            Constraint::Length(1),
            Constraint::Length(1),
            Constraint::Length(1),
            Constraint::Length(1),
        ])
        .areas(frame.area());

        let block = Block::bordered().title(self.title.as_str());
        let inner = block.inner(body);
        frame.render_widget(block, body);
        let (content, selected_row) = match &self.frame {
            Err(message) => (Text::from(message.as_str()), None),
            Ok(_) if self.objects.is_empty() => {
                (Text::from("This frame contains no objects."), None)
            }
            Ok(_) => frame_display::render(
                &self.objects,
                self.selected,
                self.reveal_selection,
                inner.width,
            ),
        };
        if let Some(row) = selected_row {
            self.scroll.reveal(row, inner.height);
            self.reveal_selection = false;
        }
        self.scroll.draw(frame, inner, content);

        let total = self.file.len();
        let mut label = if total == 0 {
            String::from("0 frames")
        } else {
            format!(
                "Frame {}/{total}   ·   Byte {}/{}",
                self.current + 1,
                self.file.offset(self.current),
                self.file.data_end,
            )
        };
        if !self.objects.is_empty() {
            label.push_str(&format!(
                "   ·   Object {}/{}",
                self.selected + 1,
                self.objects.len()
            ));
        }
        frame.render_widget(Line::from(label).bold(), status);
        frame_strip::draw(frame, ruler, strip, self.current, total);

        let hint = match &self.jump {
            Some(input) => format!("Go to frame (1–{total}) › {input}▏   Enter Go   Esc Cancel"),
            None => self.message.as_deref().unwrap_or(CONTROLS).to_owned(),
        };
        frame.render_widget(Paragraph::new(hint), help);
        if let Some(popup) = &mut self.popup {
            popup.draw(frame, body);
        }
    }
}

struct ObjectPopup {
    title: String,
    content: Text<'static>,
    scroll: Scroll,
}

impl ObjectPopup {
    fn draw(&mut self, frame: &mut Frame<'_>, area: Rect) {
        let popup = area.inner(Margin {
            horizontal: (area.width / 12).min(8),
            vertical: (area.height / 8).min(4),
        });
        let block = Block::bordered()
            .title(self.title.as_str())
            .title_bottom(" ↑/↓ Scroll  PgUp/PgDn Page  Esc Close ")
            .border_style(Color::Cyan);
        let inner = block.inner(popup);
        frame.render_widget(Clear, popup);
        frame.render_widget(block, popup);
        self.scroll.draw(frame, inner, self.content.clone());
    }
}

#[derive(Default)]
struct Scroll {
    row: u16,
    page: u16,
}

impl Scroll {
    fn handle_key(&mut self, code: KeyCode) -> bool {
        self.row = match code {
            KeyCode::Up => self.row.saturating_sub(1),
            KeyCode::Down => self.row.saturating_add(1),
            KeyCode::PageUp => self.row.saturating_sub(self.page),
            KeyCode::PageDown => self.row.saturating_add(self.page),
            _ => return false,
        };
        true
    }

    fn reveal(&mut self, row: usize, height: u16) {
        let row = u16::try_from(row).unwrap_or(u16::MAX);
        let below = row.saturating_sub(height.saturating_sub(1));
        self.row = self.row.clamp(below, row);
    }

    fn draw(&mut self, frame: &mut Frame<'_>, area: Rect, content: Text<'_>) {
        self.page = area.height;
        if area.is_empty() {
            return;
        }
        let paragraph = Paragraph::new(content).wrap(Wrap { trim: false });
        let last = paragraph
            .line_count(area.width)
            .saturating_sub(area.height as usize);
        self.row = self.row.min(u16::try_from(last).unwrap_or(u16::MAX));
        frame.render_widget(paragraph.scroll((self.row, 0)), area);
    }
}
