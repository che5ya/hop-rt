use crate::{
    cells,
    document::{Document, Result},
};
use serde_json::Value;

#[repr(C)]
#[derive(Default)]
pub struct Match {
    pub section: u32,
    pub paragraph: u32,
    pub cell: u32,
    pub page: u32,
    pub start: u32,
    pub end: u32,
}

fn index(data: &Value, key: &str) -> Option<usize> {
    data[key].as_u64()?.try_into().ok()
}
fn cell_path(hit: &Value) -> Option<cells::CellPath> {
    if let Some(nested) = hit["cellPath"].as_array() {
        return nested
            .iter()
            .map(|step| {
                Some((
                    index(step, "controlIndex")?,
                    index(step, "cellIndex")?,
                    index(step, "cellParaIndex")?,
                ))
            })
            .collect();
    }
    if let Some(single) = hit.get("cellContext") {
        return Some(vec![(
            index(single, "ctrlIdx")?,
            index(single, "cellIdx")?,
            index(single, "cellPara")?,
        )]);
    }
    Some(vec![])
}

pub fn next(
    doc: &Document,
    query: &str,
    case_sensitive: bool,
    ordinal: usize,
) -> Result<Option<Match>> {
    let hits: Vec<Value> = serde_json::from_str(&doc.core.search_all_text_native(
        query,
        case_sensitive,
        true,
    )?)?;
    // The Win32 paragraph control addresses body text and table cells.
    let editable: Vec<_> = hits
        .iter()
        .filter_map(|h| {
            if h.get("equationControl").is_some() {
                return None;
            }
            let s = index(h, "sec")?;
            let p = index(h, "para")?;
            let path = cell_path(h)?;
            let txt = &cells::resolve(&doc.core, s, p, &path).ok()?.text;
            Some((
                s,
                p,
                path,
                txt,
                index(h, "charOffset")?,
                index(h, "length")?,
            ))
        })
        .collect();
    if editable.is_empty() {
        return Ok(None);
    }
    let (s, p, path, txt, offset, length) = &editable[ordinal % editable.len()];
    let to_utf16 = |n: usize| txt.chars().take(n).map(char::len_utf16).sum::<usize>() as u32;
    let cell = cells::targets(&doc.core, *s, *p)
        .iter()
        .position(|(_, v)| v == path)
        .ok_or("찾은 셀을 열 수 없습니다.")?;
    let page: Value = serde_json::from_str(&doc.core.get_page_of_position_native(*s, *p)?)?;
    Ok(Some(Match {
        section: *s as u32,
        paragraph: *p as u32,
        cell: cell as u32,
        page: index(&page, "page").unwrap_or(0) as u32,
        start: to_utf16(*offset),
        end: to_utf16(offset + length),
    }))
}

pub fn replace_all(
    doc: &mut Document,
    query: &str,
    replacement: &str,
    case_sensitive: bool,
) -> Result<usize> {
    if query.is_empty() {
        return Ok(0);
    }
    let mut count = 0;
    doc.edit(|core| {
        let result: Value =
            serde_json::from_str(&core.replace_all_native(query, replacement, case_sensitive)?)?;
        count = index(&result, "count").ok_or("바꾸기 결과를 확인할 수 없습니다.")?;
        Ok(())
    })?;
    Ok(count)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn find_in_body_and_table() -> Result<()> {
        let mut doc = Document::blank()?;
        doc.replace(0, 0, &[], "🐈한글")?;
        let host = doc.insert_table(0, 0, 3, 1, 1)?;
        let path = cells::targets(&doc.core, 0, host)[1].1.clone();
        doc.replace(0, host, &path, "한글")?;
        let first = next(&doc, "한글", true, 0)?.ok_or("본문")?;
        assert_eq!((first.start, first.end), (2, 4));
        assert_eq!(next(&doc, "한글", true, 1)?.ok_or("셀")?.cell, 1);
        assert_eq!(replace_all(&mut doc, "한글", "hello", true)?, 2);
        assert!(next(&doc, "한글", true, 0)?.is_none());
        doc.history(false)?;
        assert!(next(&doc, "한글", true, 1)?.is_some());
        Ok(())
    }
}
