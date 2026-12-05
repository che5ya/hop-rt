use crate::document::{bitmap, render_options, Document, Result};
use std::path::Path;

#[test]
#[ignore = "scripts/test-fixtures.sh downloads the four pinned documents"]
fn upstream_documents() -> Result<()> {
    let root = std::env::var_os("HOP_RT_FIXTURES").ok_or("HOP_RT_FIXTURES is required")?;
    let options = render_options();
    for (name, encrypted) in [
        ("basic/english.hwp", false),
        ("title-table-then-inline-table.hwpx", false),
        ("hwp3-sample16-hwp5-2024-password-123456.hwp", true),
        ("HWP5-password-123456.hwpx", true),
    ] {
        let data = std::fs::read(Path::new(&root).join(name))?;
        let open = |data: &[u8]| {
            if encrypted {
                Document::unlock(data, zeroize::Zeroizing::new("123456".into()))
            } else {
                Document::load(data)
            }
        };
        let doc = open(&data)?;
        assert!(doc.core.page_count() > 0, "{name}");
        let png = bitmap(&doc.svg(0)?, &options, 800)?;
        assert!(png.data().chunks_exact(4).any(|p| p[0] < 220), "{name}");
        let (saved, _) = doc.serialize(Path::new(name))?;
        if encrypted {
            assert!(
                Document::load(&saved).is_err(),
                "{name} lost password protection"
            );
        }
        let copy = open(&saved)?;
        assert_eq!(doc.paragraph(0, 0)?, copy.paragraph(0, 0)?, "{name}");
        assert!(copy.core.page_count() > 0, "{name}");
        eprintln!("Passed {name} ({} pages)", doc.core.page_count());
    }
    Ok(())
}
