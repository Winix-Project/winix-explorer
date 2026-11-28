// SPDX-License-Identifier: GPL-3.0-or-later
use calamine::{
    open_workbook, DataType, FillPattern, FontStyle, FontWeight, HorizontalAlignment, Reader,
    SheetType, SheetVisible, Style, Xls, Xlsx, XlsxCellReader,
};
use std::collections::BTreeMap;
use std::ffi::c_void;
use std::io::{Read, Seek};
use std::sync::mpsc::{self, Receiver, Sender};
use std::thread::{self, JoinHandle};

const INPUT: &str = "/input/document";
const TILE_ROWS: u32 = 32;
const TILE_COLUMNS: u32 = 16;
const MAX_ROWS: u32 = 1_048_576;
const MAX_COLUMNS: u32 = 16_384;
const MAX_SHEETS: usize = 512;
const MAX_CELL_BYTES: usize = 512;
const MAX_BAND_CELLS: usize = 4096;
const BOLD: u32 = 1;
const ITALIC: u32 = 2;
const LEFT: u32 = 4;
const RIGHT: u32 = 8;
const CENTER: u32 = 16;

#[derive(Clone, Copy)]
struct Request {
    sheet: usize,
    row: u32,
    column: u32,
}

impl Request {
    fn contains_column(self, column: u32) -> bool {
        (self.column..self.column + TILE_COLUMNS).contains(&column)
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SheetSize {
    rows: u32,
    columns: u32,
    right_to_left: bool,
}

#[derive(Clone)]
struct Cell {
    text: String,
    flags: u32,
    colors: CellColors,
}

#[repr(C)]
#[derive(Clone)]
pub struct CellColors {
    foreground: u32,
    background: u32,
    source_foreground: u32,
    source_background: u32,
}

type Cells = BTreeMap<(u32, u32), Cell>;
type Tile = (SheetSize, Cells);

struct Band {
    row: u32,
    only_column: Option<u32>,
    cells: Cells,
}

impl Band {
    fn covers(&self, request: Request) -> bool {
        self.row == request.row && self.only_column.is_none_or(|col| col == request.column)
    }

    fn insert(&mut self, request: Request, position: (u32, u32), cell: Cell) {
        if self.only_column.is_none() && self.cells.len() >= MAX_BAND_CELLS {
            self.only_column = Some(request.column);
            self.cells.retain(|&(_, col), _| request.contains_column(col));
        }
        if self.only_column.is_none() || request.contains_column(position.1) {
            self.cells.insert(position, cell);
        }
    }
}

fn cell_text(value: &impl DataType, style: Option<&Style>, default_style: bool) -> Option<Cell> {
    let mut flags = 0;
    let mut text = if let Some(s) = value.get_string() {
        let mut end = s.len().min(MAX_CELL_BYTES);
        while !s.is_char_boundary(end) {
            end -= 1;
        }
        s[..end].to_owned()
    } else if let Some(date) = value.get_datetime() {
        flags = RIGHT;
        if date.is_duration() {
            let seconds = date.as_duration()?.num_seconds();
            let magnitude = seconds.unsigned_abs();
            let sign = if seconds < 0 { "-" } else { "" };
            format!("{sign}{}:{:02}:{:02}", magnitude / 3600, magnitude / 60 % 60, magnitude % 60)
        } else {
            let date = date.as_datetime()?;
            if date.time() == Default::default() {
                date.date().to_string()
            } else {
                date.to_string()
            }
        }
    } else if let Some(number) = value.get_int() {
        flags = RIGHT;
        number.to_string()
    } else if let Some(number) = value.get_float() {
        flags = RIGHT;
        number.to_string()
    } else if let Some(boolean) = value.get_bool() {
        if boolean { "TRUE" } else { "FALSE" }.to_owned()
    } else if let Some(error) = value.get_error() {
        error.to_string()
    } else {
        value.get_datetime_iso().or_else(|| value.get_duration_iso())
            .unwrap_or_default().chars().take(MAX_CELL_BYTES / 4).collect()
    };

    let font_color = style.and_then(|style| style.font.as_ref()).and_then(|font| font.color);
    let fill_color = style.and_then(|style| style.fill.as_ref())
        .filter(|fill| fill.pattern == FillPattern::Solid).and_then(|fill| fill.foreground_color);
    let mut colors = CellColors {
        foreground: 0,
        background: 0,
        // Excel cell styles use the RGB channels of these colors.
        source_foreground: font_color.map_or(0, |color| color.to_argb() | 0xff000000),
        source_background: fill_color.map_or(0, |color| color.to_argb() | 0xff000000),
    };
    if let Some(style) = style.filter(|_| !default_style) {
        colors.background = fill_color.map_or(0, |color| color.to_argb());
        if let Some(color) = font_color {
            if colors.background != 0 || !color.is_black() {
                colors.foreground = color.to_argb();
            }
        }
        if let Some(font) = &style.font {
            if font.weight == FontWeight::Bold {
                flags |= BOLD;
            }
            if font.style == FontStyle::Italic {
                flags |= ITALIC;
            }
        }
        if let Some(alignment) = &style.alignment {
            let horizontal = match alignment.horizontal {
                HorizontalAlignment::Left => LEFT,
                HorizontalAlignment::Center | HorizontalAlignment::CenterContinuous => CENTER,
                HorizontalAlignment::Right => RIGHT,
                _ => 0,
            };
            if horizontal != 0 {
                flags = (flags & !(LEFT | RIGHT | CENTER)) | horizontal;
            }
        }
        if let (Some(format), Some(number)) = (&style.number_format, value.as_f64()) {
            match format.format_code.as_str() {
                "0%" => text = format!("{:.0}%", number * 100.0),
                "0.0%" => text = format!("{:.1}%", number * 100.0),
                "0.00%" => text = format!("{:.2}%", number * 100.0),
                _ => {}
            }
        }
    }
    if text.is_empty() && colors.background == 0 && colors.source_background == 0 {
        return None;
    }
    Some(Cell { text, flags, colors })
}

fn sheet_names<RS: Read + Seek>(book: &impl Reader<RS>) -> Option<Vec<String>> {
    let names: Vec<_> = book.sheets_metadata().iter()
        .filter(|sheet| sheet.typ == SheetType::WorkSheet && sheet.visible == SheetVisible::Visible)
        .map(|sheet| sheet.name.clone())
        .collect();
    (!names.is_empty() && names.len() <= MAX_SHEETS
        && names.iter().all(|name| !name.is_empty() && name.len() <= 96)).then_some(names)
}

type TileReply = Result<Tile, ()>;

fn serve_xls(requests: Receiver<Request>, replies: Sender<TileReply>, names_out: Sender<Vec<String>>) {
    let Ok(mut book): Result<Xls<_>, _> = open_workbook(INPUT) else { return };
    let Some(names) = sheet_names(&book) else { return };
    if names_out.send(names.clone()).is_err() {
        return;
    }
    let mut active = None;
    for request in requests {
        if active.as_ref().is_none_or(|(index, _)| *index != request.sheet) {
            drop(active.take());
            let Ok(range) = book.worksheet_range(&names[request.sheet]) else {
                if replies.send(Err(())).is_err() {
                    break;
                }
                continue;
            };
            active = Some((request.sheet, range));
        }
        let Some((_, range)) = &active else { continue };
        let (last_row, last_col) = range.end().unwrap_or((0, 0));
        let size = SheetSize {
            rows: last_row.saturating_add(1).min(65_536),
            columns: last_col.saturating_add(1).min(256),
            right_to_left: false,
        };
        let mut cells = Cells::new();
        for row in request.row..(request.row + TILE_ROWS).min(size.rows) {
            for col in request.column..(request.column + TILE_COLUMNS).min(size.columns) {
                if let Some(cell) = range.get_value((row, col)).and_then(|value| cell_text(value, None, false)) {
                    cells.insert((row, col), cell);
                }
            }
        }
        if replies.send(Ok((size, cells))).is_err() {
            break;
        }
    }
}

fn stream_sheet<RS: Read + Seek>(
    mut reader: XlsxCellReader<'_, RS>,
    mut request: Request,
    requests: &Receiver<Request>,
    replies: &Sender<TileReply>,
) -> Option<Request> {
    let end = reader.dimensions().end;
    let mut size = SheetSize {
        rows: end.0.saturating_add(1).min(MAX_ROWS),
        columns: end.1.saturating_add(1).min(MAX_COLUMNS),
        right_to_left: reader.right_to_left(),
    };
    let mut band = None::<Band>;
    // Keep the first cell past the band so the next request can continue.
    let mut lookahead = None;
    let mut eof = false;
    loop {
        if band.as_ref().is_none_or(|cached| !cached.covers(request)) {
            let mut current = Band { row: request.row, only_column: None, cells: Cells::new() };
            while !eof {
                let cell = match lookahead.take() {
                    Some(cell) => cell,
                    None => match reader.next_cell_with_style_id() {
                        Ok(Some(cell)) => cell,
                        Ok(None) => {
                            eof = true;
                            break;
                        }
                        Err(_) => {
                            replies.send(Err(())).ok()?;
                            return requests.recv().ok();
                        }
                    },
                };
                let (row, col) = cell.0.get_position();
                if row >= MAX_ROWS || col >= MAX_COLUMNS {
                    continue;
                }
                size.rows = size.rows.max(row + 1);
                size.columns = size.columns.max(col + 1);
                if row >= request.row + TILE_ROWS {
                    lookahead = Some(cell);
                    break;
                }
                if row >= request.row && (current.only_column.is_none() || request.contains_column(col)) {
                    let style = reader.styles().get(cell.1);
                    if let Some(value) = cell_text(cell.0.get_value(), style, cell.1 == 0) {
                        current.insert(request, (row, col), value);
                    }
                }
            }
            band = Some(current);
        }
        let cached = band.as_ref()?;
        let cells = cached.cells.iter()
            .filter(|(&(_, col), _)| request.contains_column(col))
            .map(|(&position, cell)| (position, cell.clone()))
            .collect();
        replies.send(Ok((size, cells))).ok()?;
        let next = requests.recv().ok()?;
        if next.sheet != request.sheet || next.row < request.row
            || (next.row == request.row && !cached.covers(next))
        {
            return Some(next);
        }
        request = next;
    }
}

fn serve_xlsx(requests: Receiver<Request>, replies: Sender<TileReply>, names_out: Sender<Vec<String>>) {
    let Ok(mut book): Result<Xlsx<_>, _> = open_workbook(INPUT) else { return };
    let Some(names) = sheet_names(&book) else { return };
    if names_out.send(names.clone()).is_err() {
        return;
    }
    let mut next = requests.recv().ok();
    while let Some(request) = next {
        next = match book.worksheet_cells_reader(&names[request.sheet]) {
            Ok(reader) => stream_sheet(reader, request, &requests, &replies),
            Err(_) => {
                if replies.send(Err(())).is_err() {
                    return;
                }
                requests.recv().ok()
            }
        };
    }
}

pub struct Workbook {
    count: usize,
    requests: Sender<Request>,
    replies: Receiver<TileReply>,
    thread: JoinHandle<()>,
}

type SheetCallback = extern "C" fn(*mut c_void, *const u8, usize);
type CellCallback = extern "C" fn(*mut c_void, u32, u32, *const u8, usize, u32, *const CellColors);

#[no_mangle]
pub extern "C" fn winixpreview_calamine_open(
    legacy: bool, context: *mut c_void, sheet: SheetCallback,
) -> *mut Workbook {
    // Keep the workbook and its borrowing XLSX iterator on the same stack.
    let (request_tx, request_rx) = mpsc::channel();
    let (reply_tx, reply_rx) = mpsc::channel();
    let (names_tx, names_rx) = mpsc::channel();
    let Ok(thread) = thread::Builder::new().name("spreadsheet".to_owned()).spawn(move || {
        if legacy {
            serve_xls(request_rx, reply_tx, names_tx);
        } else {
            serve_xlsx(request_rx, reply_tx, names_tx);
        }
    }) else { return std::ptr::null_mut() };
    let Ok(names) = names_rx.recv() else {
        let _ = thread.join();
        return std::ptr::null_mut();
    };
    for name in &names {
        sheet(context, name.as_ptr(), name.len());
    }
    Box::into_raw(Box::new(Workbook {
        count: names.len(), requests: request_tx, replies: reply_rx, thread,
    }))
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_calamine_close(book: *mut Workbook) {
    if !book.is_null() {
        let Workbook { requests, thread, .. } = *Box::from_raw(book);
        drop(requests);
        let _ = thread.join();
    }
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_calamine_cells(
    book: &Workbook, sheet: u32, row: u32, column: u32, size: &mut SheetSize,
    context: *mut c_void, cell: CellCallback,
) -> bool {
    let sheet = sheet as usize;
    if sheet >= book.count || row >= MAX_ROWS || column >= MAX_COLUMNS
        || row % TILE_ROWS != 0 || column % TILE_COLUMNS != 0
        || book.requests.send(Request { sheet, row, column }).is_err()
    {
        return false;
    }
    let Ok(Ok((dimensions, cells))) = book.replies.recv() else { return false };
    *size = dimensions;
    for ((r, c), value) in cells {
        cell(context, r - row, c - column, value.text.as_ptr(), value.text.len(),
             value.flags, &value.colors);
    }
    true
}
