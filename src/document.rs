use crate::{adapter, pdf_font_fallbacks::add_font_fallbacks};
use adapter::DocumentCore;
use resvg::{tiny_skia, usvg};
use std::{collections::VecDeque, path::Path};

pub type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;
pub struct Document {
    pub core: DocumentCore,
    password: Option<zeroize::Zeroizing<String>>,
    undo: VecDeque<u32>,
    redo: VecDeque<u32>,
}

impl Document {
    pub fn blank() -> Result<Self> {
        let mut core = DocumentCore::new_empty();
        core.create_blank_document_native()?;
        Ok(Self::new(core))
    }

    pub fn load(bytes: &[u8]) -> Result<Self> {
        Ok(Self::new(DocumentCore::from_bytes(bytes)?))
    }

    pub fn unlock(bytes: &[u8], password: zeroize::Zeroizing<String>) -> Result<Self> {
        let mut doc = Self::new(DocumentCore::from_bytes_with_password(
            bytes,
            password.as_bytes(),
        )?);
        doc.password = Some(password);
        Ok(doc)
    }

    fn new(core: DocumentCore) -> Self {
        Self {
            core,
            password: None,
            undo: VecDeque::new(),
            redo: VecDeque::new(),
        }
    }

    pub fn paragraph(&self, section: usize, paragraph: usize) -> Result<&str> {
        Ok(&self
            .core
            .document()
            .sections
            .get(section)
            .and_then(|s| s.paragraphs.get(paragraph))
            .ok_or("문단을 찾을 수 없습니다.")?
            .text)
    }

    pub(crate) fn edit(&mut self, op: impl FnOnce(&mut DocumentCore) -> Result<()>) -> Result<()> {
        let before = self.core.save_snapshot_native();
        if let Err(e) = op(&mut self.core) {
            self.core.restore_snapshot_native(before)?;
            self.core.discard_snapshot_native(before);
            return Err(e);
        }
        for id in self.redo.drain(..) {
            self.core.discard_snapshot_native(id);
        }
        self.undo.push_back(before);
        if self.undo.len() > 8 {
            self.core
                .discard_snapshot_native(self.undo.pop_front().unwrap());
        }
        Ok(())
    }

    pub fn history(&mut self, redo: bool) -> Result<()> {
        let (from, to) = if redo {
            (&mut self.redo, &mut self.undo)
        } else {
            (&mut self.undo, &mut self.redo)
        };
        let saved = *from.back().ok_or("복원할 편집 기록이 없습니다.")?;
        let current = self.core.save_snapshot_native();
        self.core.restore_snapshot_native(saved)?;
        from.pop_back();
        self.core.discard_snapshot_native(saved);
        to.push_back(current);
        Ok(())
    }

    // Change the differing span only so character runs outside the edit survive.
    pub fn replace(
        &mut self,
        sec: usize,
        para: usize,
        path: &[(usize, usize, usize)],
        text: &str,
    ) -> Result<()> {
        let old: Vec<char> = crate::cells::resolve(&self.core, sec, para, path)?
            .text
            .chars()
            .collect();
        let normalized = text.replace("\r\n", "\n").replace('\r', "\n");
        let new: Vec<char> = normalized.chars().collect();
        if old == new {
            return Ok(());
        }
        let prefix = old.iter().zip(&new).take_while(|(a, b)| a == b).count();
        let suffix = old[prefix..]
            .iter()
            .rev()
            .zip(new[prefix..].iter().rev())
            .take_while(|(a, b)| a == b)
            .count();
        let removed = old.len() - prefix - suffix;
        let inserted: String = new[prefix..new.len() - suffix].iter().collect();
        self.edit(|core| {
            let mut path = path.to_vec();
            if removed > 0 {
                if path.is_empty() {
                    core.delete_text_native(sec, para, prefix, removed)?;
                } else {
                    core.delete_text_in_cell_by_path(sec, para, &path, prefix, removed)?;
                }
            }
            let mut position = prefix;
            for (i, line) in inserted.split('\n').enumerate() {
                if i > 0 {
                    if path.is_empty() {
                        adapter::split_paragraph_for_editing(core, sec, para + i - 1, position)?;
                    } else {
                        core.split_paragraph_in_cell_by_path(sec, para, &path, position, None)?;
                        path.last_mut().unwrap().2 += 1;
                    }
                    position = 0;
                }
                if !line.is_empty() {
                    if path.is_empty() {
                        core.insert_text_native(sec, para + i, position, line)?;
                    } else {
                        core.insert_text_in_cell_by_path(sec, para, &path, position, line)?;
                    }
                }
                position += line.chars().count();
            }
            Ok(())
        })
    }

    pub fn format(
        &mut self,
        sec: usize,
        para: usize,
        path: &[(usize, usize, usize)],
        range: (usize, usize),
        props: &str,
    ) -> Result<()> {
        self.edit(|core| {
            if path.is_empty() {
                core.apply_char_format_native(sec, para, range.0, range.1, props)?;
            } else {
                core.apply_char_format_in_cell_by_path(sec, para, path, range.0, range.1, props)?;
            }
            Ok(())
        })
    }

    pub fn insert_table(
        &mut self,
        sec: usize,
        para: usize,
        offset: usize,
        rows: u16,
        cols: u16,
    ) -> Result<usize> {
        let mut host = 0;
        self.edit(|core| {
            let response: serde_json::Value =
                serde_json::from_str(&core.create_table_native(sec, para, offset, rows, cols)?)?;
            host = response["paraIdx"]
                .as_u64()
                .ok_or("새 표의 문단을 찾을 수 없습니다.")? as usize;
            Ok(())
        })?;
        Ok(host)
    }

    pub fn svg(&self, page: u32) -> Result<String> {
        Ok(add_font_fallbacks(&self.core.render_page_svg_native(page)?))
    }

    pub fn pdf(&self) -> Result<Vec<u8>> {
        let pages = (0..self.core.page_count())
            .map(|p| self.svg(p))
            .collect::<Result<Vec<_>>>()?;
        let mut fonts = Vec::new();
        if let Ok(exe) = std::env::current_exe() {
            let directory = exe.with_file_name("fonts");
            if directory.is_dir() {
                fonts.push(directory);
            }
        }
        #[cfg(test)]
        fonts.push(Path::new(env!("CARGO_MANIFEST_DIR")).join("assets"));
        Ok(adapter::searchable_pdf_from_svg_pages(&pages, fonts)?)
    }

    pub fn serialize(&self, path: &Path) -> Result<(Vec<u8>, bool)> {
        let ext = path.extension().and_then(|s| s.to_str()).unwrap_or("");
        let result = if ext.eq_ignore_ascii_case("hwpx") {
            match &self.password {
                Some(p) => self
                    .core
                    .export_hwpx_native_with_password_and_report(p.as_bytes())?,
                None => self.core.export_hwpx_native_with_report()?,
            }
        } else if ext.eq_ignore_ascii_case("hwp") {
            match &self.password {
                Some(p) => self
                    .core
                    .export_hwp_with_adapter_snapshot_with_password_and_report(p.as_bytes())?,
                None => self.core.export_hwp_with_adapter_snapshot_with_report()?,
            }
        } else {
            return Err("HWP 또는 HWPX 확장자가 필요합니다.".into());
        };
        let (data, report) = result.into_parts();
        Ok((data, !report.is_empty()))
    }
}

pub fn render_options() -> usvg::Options<'static> {
    let mut options = usvg::Options::default();
    options.font_family = "Noto Sans KR".into();
    options.image_href_resolver.resolve_string = Box::new(|_, _| None);
    let db = options.fontdb_mut();
    db.load_system_fonts();
    db.load_font_data(include_bytes!("../assets/NotoSansKR-Regular.ttf").to_vec());
    #[cfg(windows)]
    {
        db.set_sans_serif_family("Noto Sans KR");
        // usvg falls back to the generic serif face after the document's
        // requested families. RT language packs vary between installations.
        db.set_serif_family("Noto Sans KR");
        db.set_monospace_family("Noto Sans KR");
    }
    options
}

pub fn bitmap(svg: &str, options: &usvg::Options, max_side: u32) -> Result<tiny_skia::Pixmap> {
    let tree = usvg::Tree::from_str(svg, options)?;
    let size = tree.size();
    let scale = max_side.clamp(32, 2400) as f32 / size.width().max(size.height());
    let width = (size.width() * scale).round().max(1.) as u32;
    let height = (size.height() * scale).round().max(1.) as u32;
    let mut pixmap =
        tiny_skia::Pixmap::new(width, height).ok_or("페이지 비트맵을 할당할 수 없습니다.")?;
    pixmap.fill(tiny_skia::Color::WHITE);
    resvg::render(
        &tree,
        tiny_skia::Transform::from_scale(scale, scale),
        &mut pixmap.as_mut(),
    );
    for pixel in pixmap.data_mut().chunks_exact_mut(4) {
        pixel.swap(0, 2);
    }
    Ok(pixmap)
}
