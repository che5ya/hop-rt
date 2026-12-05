#![cfg_attr(windows, windows_subsystem = "windows")]
mod adapter;
mod cells;
mod document;
mod objects;
mod pdf_font_fallbacks;
#[cfg(any(windows, test))]
mod search;
mod smoke;
#[cfg(windows)]
mod windows;

#[cfg(windows)]
fn main() {
    if std::env::args_os().nth(1).as_deref() == Some(std::ffi::OsStr::new("--self-test")) {
        if let Err(e) = smoke::check() {
            eprintln!("{e}");
            std::process::exit(1);
        }
        println!(
            "PASS: HWP, HWPX, table editing, rendering, searchable PDF, equations, shapes, memos"
        );
        return;
    }
    windows::run();
}

#[cfg(not(windows))]
fn main() {
    eprintln!("HOP RT requires Windows ARM32.");
}

#[cfg(test)]
mod tests {
    use super::document::*;
    use std::path::Path;

    #[test]
    fn target_smoke_test() -> Result<()> {
        super::smoke::check()
    }

    #[test]
    fn edit_render_save_reopen() -> Result<()> {
        let mut doc = Document::blank()?;
        doc.replace(0, 0, &[], "첫 문단 🐈\r\nSecond paragraph")?;
        assert_eq!(doc.paragraph(0, 1)?, "Second paragraph");
        doc.replace(0, 0, &[], "첫 번째 문단 🐈")?;
        doc.history(false)?;
        assert_eq!(doc.paragraph(0, 0)?, "첫 문단 🐈");
        doc.history(true)?;
        doc.format(0, 0, &[], (0, 1), r#"{"bold":true}"#)?;
        for name in ["sample.hwp", "sample.hwpx"] {
            let (data, _) = doc.serialize(Path::new(name))?;
            let opened = Document::load(&data)?;
            assert_eq!(opened.paragraph(0, 0)?, "첫 번째 문단 🐈");
            assert_eq!(opened.paragraph(0, 1)?, "Second paragraph");
            let svg = opened.svg(0)?;
            let pixels = bitmap(&svg, &render_options(), 800)?;
            assert!(pixels.data().chunks_exact(4).any(|p| p[0] < 128));
            assert!(opened.pdf()?.starts_with(b"%PDF-"));
        }
        assert!(Document::load(b"invalid").is_err());
        Ok(())
    }
}

#[cfg(test)]
mod fixture_tests;
