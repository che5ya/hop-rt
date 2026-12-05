//! Win32 runs callbacks on its UI thread. All buffers stay owned by App and
//! are borrowed by C only until the next callback that replaces that buffer.
use crate::document::{bitmap, render_options, Document, Result};
use std::{
    ffi::{OsStr, OsString},
    fs::{self, File, OpenOptions},
    io::{Read, Write},
    os::windows::ffi::{OsStrExt, OsStringExt},
    path::{Path, PathBuf},
    slice,
};

extern "C" {
    fn editor_run(app: *mut std::ffi::c_void, argument: *const u16) -> i32;
}

pub struct App {
    doc: Document,
    objects: Vec<crate::objects::Entry>,
    options: Option<resvg::usvg::Options<'static>>,
    message: Vec<u16>,
    pixels: Option<resvg::tiny_skia::Pixmap>,
    source: Option<(PathBuf, blake3::Hash)>,
    targets: Vec<(String, crate::cells::CellPath)>,
    cell_path: crate::cells::CellPath,
}

fn wide(s: &OsStr) -> Vec<u16> {
    s.encode_wide().chain(Some(0)).collect()
}
unsafe fn wide_input<'a>(s: *const u16) -> &'a [u16] {
    let mut len = 0;
    while *s.add(len) != 0 {
        len += 1;
    }
    slice::from_raw_parts(s, len)
}

pub fn run() {
    let argument = std::env::args_os().nth(1).unwrap_or_default();
    let mut app = App {
        objects: vec![],
        doc: Document::blank().expect("embedded blank HWP"),
        options: None,
        message: vec![0],
        pixels: None,
        source: None,
        targets: vec![],
        cell_path: vec![],
    };
    unsafe {
        editor_run(
            std::ptr::from_mut(&mut app).cast(),
            wide(&argument).as_ptr(),
        );
    }
}

fn read_document(path: &Path) -> Result<Vec<u8>> {
    const LIMIT: u64 = 128 << 20;
    let f = File::open(path)?;
    if f.metadata()?.len() > LIMIT {
        return Err("128 MiB를 초과하는 문서입니다.".into());
    }
    let mut data = Vec::new();
    f.take(LIMIT + 1).read_to_end(&mut data)?;
    if data.len() as u64 > LIMIT {
        return Err("문서 크기 제한을 초과했습니다.".into());
    }
    Ok(data)
}

fn atomic_write(path: &Path, data: &[u8]) -> Result<()> {
    let directory = path.parent().ok_or("저장할 폴더가 없습니다.")?;
    for serial in 0..100 {
        let temp = directory.join(format!(".hop-{}-{serial}.tmp", std::process::id()));
        let mut file = match OpenOptions::new().write(true).create_new(true).open(&temp) {
            Err(e) if e.kind() == std::io::ErrorKind::AlreadyExists => continue,
            value => value?,
        };
        let result = (|| {
            file.write_all(data)?;
            file.sync_all()?;
            drop(file);
            fs::rename(&temp, path)
        })();
        if result.is_err() {
            let _ = fs::remove_file(temp);
        }
        return Ok(result?);
    }
    Err("임시 파일을 만들 수 없습니다.".into())
}

impl App {
    fn report(&mut self, result: Result<()>) -> i32 {
        match result {
            Ok(()) => 1,
            Err(e) => {
                self.message = wide(OsStr::new(&e.to_string()));
                0
            }
        }
    }

    fn file_command(&mut self, command: i32, path: &Path) -> Result<i32> {
        match command {
            1 => {
                self.doc = Document::blank()?;
                self.source = None;
            }
            2 => {
                let data = read_document(path)?;
                let doc = match Document::load(&data) {
                    Err(e) if e.to_string().contains("비밀번호가 필요한 암호 문서") => {
                        return Ok(-2)
                    }
                    other => other?,
                };
                self.source = Some((path.to_owned(), blake3::hash(&data)));
                self.doc = doc;
            }
            3 | 5 => {
                if let Some((original, hash)) = &self.source {
                    if original == path && blake3::hash(&read_document(path)?) != *hash {
                        return Err(
                            "디스크의 원본이 변경되었습니다. 다른 이름으로 저장하세요.".into()
                        );
                    }
                }
                let (bytes, loss) = self.doc.serialize(path)?;
                if loss && command != 5 {
                    return Ok(-1);
                }
                atomic_write(path, &bytes)?;
                self.source = Some((path.to_owned(), blake3::hash(&bytes)));
            }
            4 => {
                if !path
                    .extension()
                    .is_some_and(|e| e.eq_ignore_ascii_case("pdf"))
                {
                    return Err("PDF 확장자가 필요합니다.".into());
                }
                atomic_write(path, &self.doc.pdf()?)?;
            }
            _ => return Err("알 수 없는 파일 작업".into()),
        }
        Ok(1)
    }
}

#[no_mangle]
unsafe extern "C" fn hop_file(app: &mut App, command: i32, path: *const u16) -> i32 {
    let path = PathBuf::from(OsString::from_wide(wide_input(path)));
    match app.file_command(command, &path) {
        Ok(status) => status,
        Err(e) => app.report(Err(e)),
    }
}

#[no_mangle]
extern "C" fn hop_error(app: &App) -> *const u16 {
    app.message.as_ptr()
}

#[no_mangle]
extern "C" fn hop_pages(app: &App) -> u32 {
    app.doc.core.page_count()
}

#[no_mangle]
extern "C" fn hop_sections(app: &App) -> usize {
    app.doc.core.document().sections.len()
}

#[no_mangle]
extern "C" fn hop_paragraphs(app: &App, sec: usize) -> usize {
    app.doc.core.get_paragraph_count_native(sec).unwrap_or(0)
}

#[no_mangle]
extern "C" fn hop_text(app: &mut App, sec: usize, para: usize) -> *const u16 {
    app.message = wide(OsStr::new(
        crate::cells::resolve(&app.doc.core, sec, para, &app.cell_path)
            .map(|p| p.text.as_str())
            .unwrap_or(""),
    ));
    app.message.as_ptr()
}

#[no_mangle]
unsafe extern "C" fn hop_replace(app: &mut App, sec: usize, para: usize, text: *const u16) -> i32 {
    let result = String::from_utf16(wide_input(text))
        .map_err(Into::into)
        .and_then(|s| app.doc.replace(sec, para, &app.cell_path, &s));
    app.report(result)
}

#[no_mangle]
extern "C" fn hop_history(app: &mut App, redo: i32) -> i32 {
    let result = app.doc.history(redo != 0);
    app.report(result)
}

#[no_mangle]
unsafe extern "C" fn hop_format(
    app: &mut App,
    sec: usize,
    para: usize,
    start: usize,
    end: usize,
    json: *const u8,
) -> i32 {
    let props = std::ffi::CStr::from_ptr(json.cast()).to_str();
    let result = props.map_err(Into::into).and_then(|props| {
        app.doc
            .format(sec, para, &app.cell_path, (start, end), props)
    });
    app.report(result)
}

#[no_mangle]
extern "C" fn hop_bitmap(
    app: &mut App,
    page: u32,
    max_side: u32,
    w: &mut i32,
    h: &mut i32,
) -> *const u8 {
    let result = app.doc.svg(page).and_then(|svg| {
        bitmap(
            &svg,
            app.options.get_or_insert_with(render_options),
            max_side,
        )
    });
    match result {
        Ok(image) => {
            *w = image.width() as i32;
            *h = image.height() as i32;
            app.pixels = Some(image);
            app.pixels.as_ref().unwrap().data().as_ptr()
        }
        Err(e) => {
            app.report(Err(e));
            std::ptr::null()
        }
    }
}

#[no_mangle]
extern "C" fn hop_targets(app: &mut App, sec: usize, para: usize) -> usize {
    app.targets = crate::cells::targets(&app.doc.core, sec, para);
    app.targets.len()
}
#[no_mangle]
extern "C" fn hop_target_label(app: &mut App, index: usize) -> *const u16 {
    app.message = wide(OsStr::new(&app.targets[index].0));
    app.message.as_ptr()
}
#[no_mangle]
extern "C" fn hop_select_target(app: &mut App, index: usize) {
    app.cell_path = app
        .targets
        .get(index)
        .map(|t| t.1.clone())
        .unwrap_or_default();
}
#[no_mangle]
extern "C" fn hop_table(
    app: &mut App,
    sec: usize,
    para: usize,
    offset: usize,
    rows: u16,
    cols: u16,
    host: &mut usize,
) -> i32 {
    let result = if app.cell_path.is_empty() {
        app.doc
            .insert_table(sec, para, offset, rows, cols)
            .map(|p| *host = p)
    } else {
        Err("새 표를 넣으려면 본문을 선택하세요.".into())
    };
    app.report(result)
}
#[no_mangle]
unsafe extern "C" fn hop_picture(
    app: &mut App,
    sec: usize,
    para: usize,
    offset: usize,
    path: *const u16,
) -> i32 {
    let file = PathBuf::from(OsString::from_wide(wide_input(path)));
    let result = (|| {
        let data = read_document(&file)?;
        let img = image::ImageReader::new(std::io::Cursor::new(&data)).with_guessed_format()?;
        let ext = match img.format() {
            Some(image::ImageFormat::Png) => "png",
            Some(image::ImageFormat::Jpeg) => "jpg",
            _ => return Err("PNG 또는 JPEG 그림을 선택하세요.".into()),
        };
        let (w, h) = img.into_dimensions()?;
        let scale = 75.0_f64.min(42000.0_f64 / w.max(1) as f64);
        app.doc.edit(|core| {
            core.insert_picture_native(
                sec,
                para,
                offset,
                &app.cell_path,
                &data,
                (w as f64 * scale) as u32,
                (h as f64 * scale) as u32,
                w,
                h,
                ext,
                "",
                None,
                None,
            )?;
            Ok(())
        })
    })();
    app.report(result)
}

#[repr(C)]
pub struct Caret {
    section: u32,
    paragraph: u32,
    cell: u32,
    utf16: u32,
}
#[no_mangle]
extern "C" fn hop_hit(app: &App, page: u32, x: f64, y: f64, caret: &mut Caret) -> i32 {
    let hit = (|| -> Result<Caret> {
        let info: serde_json::Value =
            serde_json::from_str(&app.doc.core.get_page_info_native(page)?)?;
        let pos = app
            .doc
            .core
            .native_hit_test(
                page,
                x * info["width"].as_f64().ok_or("width")?,
                y * info["height"].as_f64().ok_or("height")?,
            )?
            .position;
        let path: crate::cells::CellPath = pos
            .cell_path
            .iter()
            .map(|c| (c.control as usize, c.cell as usize, c.paragraph as usize))
            .collect();
        let (s, p) = (pos.section as usize, pos.paragraph as usize);
        let index = crate::cells::targets(&app.doc.core, s, p)
            .iter()
            .position(|(_, v)| *v == path)
            .ok_or("cell")?;
        let text = &crate::cells::resolve(&app.doc.core, s, p, &path)?.text;
        Ok(Caret {
            section: pos.section,
            paragraph: pos.paragraph,
            cell: index as u32,
            utf16: text
                .chars()
                .take(pos.scalar_offset as usize)
                .map(char::len_utf16)
                .sum::<usize>() as u32,
        })
    })();
    if let Ok(found) = hit {
        *caret = found;
        1
    } else {
        0
    }
}

#[no_mangle]
extern "C" fn hop_smoke(app: &mut App) -> i32 {
    app.report(crate::smoke::check())
}

#[no_mangle]
unsafe extern "C" fn hop_unlock(app: &mut App, path: *const u16, password: *const u16) -> i32 {
    let path = PathBuf::from(OsString::from_wide(wide_input(path)));
    let result = (|| {
        let data = read_document(&path)?;
        let password = zeroize::Zeroizing::new(String::from_utf16(wide_input(password))?);
        let doc = Document::unlock(&data, password)?;
        app.doc = doc;
        app.source = Some((path, blake3::hash(&data)));
        Ok(())
    })();
    app.report(result)
}

#[no_mangle]
extern "C" fn hop_objects(app: &mut App, sec: usize, para: usize) -> i32 {
    match crate::objects::entries(&app.doc, sec, para, &app.cell_path) {
        Ok(entries) => {
            app.objects = entries;
            app.objects.len() as i32
        }
        Err(e) => {
            app.report(Err(e));
            -1
        }
    }
}

#[repr(C)]
pub struct ObjectInfo {
    width: u32,
    height: u32,
    shape: i32,
    editable: i32,
    removable: i32,
}
#[no_mangle]
extern "C" fn hop_object_label(app: &mut App, index: usize) -> *const u16 {
    app.message = wide(OsStr::new(&app.objects[index].label));
    app.message.as_ptr()
}
#[no_mangle]
extern "C" fn hop_object_info(app: &mut App, index: usize, info: &mut ObjectInfo) -> *const u16 {
    let object = &app.objects[index];
    *info = ObjectInfo {
        width: object.width,
        height: object.height,
        shape: matches!(object.kind, crate::objects::Kind::Shape(_)) as i32,
        editable: object.editable as i32,
        removable: (object.editable && object.id.is_some()) as i32,
    };
    app.message = wide(OsStr::new(&object.text));
    app.message.as_ptr()
}

#[no_mangle]
unsafe extern "C" fn hop_object_change(
    app: &mut App,
    index: usize,
    sec: usize,
    para: usize,
    start: usize,
    end: usize,
    value: *const u16,
    width: u32,
    height: u32,
    remove: i32,
) -> i32 {
    let value = String::from_utf16_lossy(wide_input(value)).replace("\r\n", "\n");
    let at = crate::objects::Selection {
        section: sec,
        paragraph: para,
        path: &app.cell_path,
        start,
        end,
    };
    let result = app.objects[index].apply(&mut app.doc, at, &value, (width, height), remove != 0);
    app.report(result)
}

#[no_mangle]
unsafe extern "C" fn hop_find(
    app: &mut App,
    query: *const u16,
    case_sensitive: i32,
    ordinal: usize,
    hit: &mut crate::search::Match,
) -> i32 {
    let query = String::from_utf16_lossy(wide_input(query));
    match crate::search::next(&app.doc, &query, case_sensitive != 0, ordinal) {
        Ok(Some(found)) => {
            *hit = found;
            1
        }
        Ok(None) => 0,
        Err(e) => {
            app.report(Err(e));
            -1
        }
    }
}
#[no_mangle]
unsafe extern "C" fn hop_replace_all(
    app: &mut App,
    query: *const u16,
    replacement: *const u16,
    case_sensitive: i32,
) -> i32 {
    let query = String::from_utf16_lossy(wide_input(query));
    let replacement = String::from_utf16_lossy(wide_input(replacement));
    match crate::search::replace_all(&mut app.doc, &query, &replacement, case_sensitive != 0) {
        Ok(count) => count as i32,
        Err(e) => {
            app.report(Err(e));
            -1
        }
    }
}
