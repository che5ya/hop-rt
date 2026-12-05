use crate::{
    cells,
    document::{bitmap, render_options, Document, Result},
};
use std::path::Path;

/// Runs on the actual target CPU as well as the build machine.
pub fn check() -> Result<()> {
    let mut doc = Document::blank()?;
    doc.replace(0, 0, &[], "한글 ARM32 🐈\r\nHOP")?;
    let host = doc.insert_table(0, 1, 3, 2, 2)?;
    let choices = cells::targets(&doc.core, 0, host);
    let path = &choices.get(1).ok_or("표 셀 생성 실패")?.1;
    doc.replace(0, host, path, "표 안의 글자")?;
    doc.format(0, host, path, (0, 1), r#"{"bold":true}"#)?;
    let options = render_options();
    for ext in ["test.hwp", "test.hwpx"] {
        let (bytes, _) = doc.serialize(Path::new(ext))?;
        let mut copy = Document::load(&bytes)?;
        if copy.paragraph(0, 0)? != "한글 ARM32 🐈"
            || cells::resolve(&copy.core, 0, host, path)?.text != "표 안의 글자"
        {
            return Err(format!("{ext} 문서 왕복 검증 실패").into());
        }
        let svg = copy.svg(0)?;
        let page = bitmap(&svg, &options, 600)?;
        if !page.data().chunks_exact(4).any(|p| p[0] < 128) {
            if let Some(dir) = std::env::var_os("HOP_SELF_TEST_OUTPUT") {
                std::fs::write(Path::new(&dir).join("page.svg"), &svg)?;
                page.save_png(Path::new(&dir).join("page.png"))?;
            }
            return Err(format!(
                "{ext}: 페이지 렌더링 실패 ({} × {}, SVG {} bytes)",
                page.width(),
                page.height(),
                svg.len()
            )
            .into());
        }
        // Color emoji fonts can trigger rhwp's documented outline fallback
        // for a page. Exercise searchable output with the bundled Korean font.
        copy.replace(0, 0, &[], "한글 ARM32")?;
        let pdf = copy.pdf()?;
        if !pdf.starts_with(b"%PDF-") || !pdf.windows(10).any(|w| w == b"/ToUnicode") {
            return Err("PDF 내보내기 실패".into());
        }
        if let Some(dir) = std::env::var_os("HOP_SELF_TEST_OUTPUT") {
            std::fs::write(Path::new(&dir).join(format!("{ext}.pdf")), pdf)?;
        }
    }
    crate::objects::check()
}
