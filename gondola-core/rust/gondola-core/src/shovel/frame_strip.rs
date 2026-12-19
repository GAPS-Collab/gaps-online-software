use ratatui::{
    Frame,
    layout::Rect,
    style::Stylize,
    text::{Line, Span},
};

pub fn draw(frame: &mut Frame<'_>, ruler: Rect, strip: Rect, current: usize, total: usize) {
    let width = usize::from(strip.width);
    if strip.is_empty() || total == 0 {
        return;
    }

    // Keep a fixed page while stepping through it so the highlight moves with each frame.
    let has_edges = total > width && width >= 3;
    let edge_width = usize::from(has_edges);
    let capacity = width - 2 * edge_width;
    let start = current / capacity * capacity;
    let end = start + (total - start).min(capacity);

    let mut marks = Vec::with_capacity(capacity + 2 * edge_width);
    if has_edges {
        marks.push(edge(start > 0, "‹"));
    }
    for index in start..end {
        marks.push(match index.cmp(&current) {
            std::cmp::Ordering::Less => Span::raw("│").cyan(),
            std::cmp::Ordering::Equal => Span::raw("█").light_green(),
            std::cmp::Ordering::Greater => Span::raw("│").dark_gray(),
        });
    }
    if has_edges && end < total {
        marks.push(edge(true, "›"));
    }

    let mut labels = vec![b' '; width];
    for (column, number) in (start + 1..=end).enumerate() {
        if number == 1 || number.is_multiple_of(10) {
            let label = number.to_string();
            let right = column + edge_width + 1;
            if let Some(left) = right.checked_sub(label.len())
                && left >= edge_width
            {
                labels[left..right].copy_from_slice(label.as_bytes());
            }
        }
    }

    frame.render_widget(
        Line::from(String::from_utf8(labels).expect("ruler labels are ASCII")).dark_gray(),
        ruler,
    );
    frame.render_widget(Line::from(marks), strip);
}

fn edge(hidden_frames: bool, symbol: &'static str) -> Span<'static> {
    Span::raw(if hidden_frames { symbol } else { " " }).dark_gray()
}
