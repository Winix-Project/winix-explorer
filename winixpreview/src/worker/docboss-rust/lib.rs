// SPDX-License-Identifier: GPL-3.0-or-later
use std::ffi::{CStr, OsStr, c_char};
use std::fs::File;
use std::io::Read;
use std::os::unix::ffi::OsStrExt;
use std::panic::catch_unwind;
use std::path::Path;
use std::ptr;
use std::sync::Arc;

use docboss_font::FontDatabase;
use docboss_layout::Layout;
use docboss_render::Pixmap;

extern "C" {
    fn winixpreview_docboss_font_count() -> usize;
    fn winixpreview_docboss_font_path(index: usize) -> *const c_char;
    fn winixpreview_docboss_font_covers(path: *const u8, length: usize, index: u32, character: u32)
        -> bool;
}

#[repr(C)]
pub struct PageSize {
    width: f32,
    height: f32,
}

#[repr(C)]
pub struct RasterView {
    pixels: *const u8,
    width: u32,
    height: u32,
}

fn system_font_covers(path: &Path, index: u32, character: char) -> bool {
    let path = path.as_os_str().as_bytes();
    unsafe { winixpreview_docboss_font_covers(path.as_ptr(), path.len(), index, character as u32) }
}

fn open(path: &Path, byte_limit: usize) -> Option<Layout> {
    let mut bytes = Vec::new();
    File::open(path)
        .ok()?
        .take(byte_limit as u64 + 1)
        .read_to_end(&mut bytes)
        .ok()?;
    if bytes.len() > byte_limit {
        return None;
    }
    let document = docboss_core::read(&bytes).ok()?;
    drop(bytes);

    let mut fonts = FontDatabase::new();
    for index in 0..unsafe { winixpreview_docboss_font_count() } {
        // The worker retains the Fontconfig results for its entire lifetime.
        let path = unsafe { CStr::from_ptr(winixpreview_docboss_font_path(index)) };
        fonts.add_file(Path::new(OsStr::from_bytes(path.to_bytes())));
    }
    fonts.add_document_fonts(&document.fonts);
    fonts.set_system_font_coverage(system_font_covers);
    Some(docboss_layout::layout(&document, &Arc::new(fonts)))
}

// These entry points are called only by the worker, which owns the returned
// handles. A raster view borrows its pixel buffer until its handle is closed.
#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_open(
    path: *const c_char,
    byte_limit: usize,
) -> *mut Layout {
    let path = Path::new(OsStr::from_bytes(unsafe { CStr::from_ptr(path) }.to_bytes()));
    match catch_unwind(|| open(path, byte_limit)) {
        Ok(Some(layout)) => Box::into_raw(Box::new(layout)),
        _ => ptr::null_mut(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_close(layout: *mut Layout) {
    drop(unsafe { Box::from_raw(layout) });
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_page_count(layout: &Layout) -> usize {
    layout.pages.len()
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_page_size(layout: &Layout, index: usize) -> PageSize {
    match layout.pages.get(index) {
        Some(page) => PageSize { width: page.width, height: page.height },
        None => PageSize { width: 0.0, height: 0.0 },
    }
}

fn render(layout: &Layout, index: usize, width: u32, height: u32) -> Option<Pixmap> {
    let page = layout.pages.get(index)?;
    let width_limit = width as f32;
    let height_limit = height as f32;
    let mut scale = (width_limit / page.width).min(height_limit / page.height);
    if !scale.is_finite() || scale <= 0.0 {
        return None;
    }
    // DocBoss rounds up. Keep its allocation within the worker's pixel budget
    // even when the floating-point scale rounds slightly above the target.
    if (page.width * scale).ceil() > width_limit || (page.height * scale).ceil() > height_limit {
        scale = scale.next_down();
    }
    let raster = docboss_render::render_page(layout, index, scale).ok()?;
    (raster.width <= width && raster.height <= height).then_some(raster)
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_render(
    layout: &Layout,
    index: usize,
    width: u32,
    height: u32,
) -> *mut Pixmap {
    match catch_unwind(|| render(layout, index, width, height)) {
        Ok(Some(raster)) => Box::into_raw(Box::new(raster)),
        _ => ptr::null_mut(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_raster_view(raster: &Pixmap) -> RasterView {
    RasterView { pixels: raster.data.as_ptr(), width: raster.width, height: raster.height }
}

#[no_mangle]
pub unsafe extern "C" fn winixpreview_docboss_free_raster(raster: *mut Pixmap) {
    drop(unsafe { Box::from_raw(raster) });
}
