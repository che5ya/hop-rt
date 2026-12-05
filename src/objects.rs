//! Native controls exposed by the Win32 object editor.
use crate::{
    cells,
    document::{Document, Result},
};
use rhwp::model::control::Control;
use serde_json::{json, Value};

#[derive(Clone, Copy, PartialEq)]
pub enum Kind {
    Equation,
    Memo,
    Shape(&'static str),
}
pub struct Entry {
    pub kind: Kind,
    pub id: Option<usize>,
    pub label: String,
    pub text: String,
    pub width: u32,
    pub height: u32,
    pub editable: bool,
}

impl Entry {
    fn new(kind: Kind, label: &str) -> Self {
        Self {
            kind,
            id: None,
            label: label.into(),
            text: String::new(),
            width: 90,
            height: 45,
            editable: true,
        }
    }
}

pub fn entries(
    doc: &Document,
    sec: usize,
    para: usize,
    path: &cells::CellPath,
) -> Result<Vec<Entry>> {
    let paragraph = cells::resolve(&doc.core, sec, para, path)?;
    let mut list = Vec::new();
    if path.is_empty() {
        list.push(Entry::new(Kind::Equation, "새 수식"));
        for (kind, label) in [
            ("rectangle", "새 사각형"),
            ("ellipse", "새 타원"),
            ("line", "새 선"),
        ] {
            list.push(Entry::new(Kind::Shape(kind), label));
        }
        for (index, object) in paragraph.controls.iter().enumerate() {
            let mut entry = match object {
                Control::Equation(eq) => {
                    let mut entry = Entry::new(Kind::Equation, &format!("수식 · {}", index + 1));
                    entry.text = eq.script.clone();
                    entry
                }
                Control::Shape(shape) => {
                    let mut entry = Entry::new(Kind::Shape(""), &format!("도형 · {}", index + 1));
                    // Native HWP lengths are hundredths of a point.
                    entry.width = shape.common().width.div_ceil(100);
                    entry.height = shape.common().height.div_ceil(100);
                    entry
                }
                _ => continue,
            };
            entry.id = Some(index);
            list.push(entry);
        }
    }
    list.push(Entry::new(Kind::Memo, "선택한 범위에 새 메모"));
    let notes: Vec<Value> = serde_json::from_str(&doc.core.get_memo_list_json())?;
    for note in notes {
        let Some(id) = note["id"].as_u64() else {
            continue;
        };
        let mut entry = Entry::new(
            Kind::Memo,
            &format!(
                "{}쪽 · 메모 {} · {}",
                note["page"],
                id,
                note["author"].as_str().unwrap_or("")
            ),
        );
        entry.id = Some(id as usize);
        entry.text = note["text"].as_str().unwrap_or("").into();
        entry.editable = note["editable"].as_bool().unwrap_or(false);
        list.push(entry);
    }
    Ok(list)
}

pub struct Selection<'a> {
    pub section: usize,
    pub paragraph: usize,
    pub path: &'a cells::CellPath,
    pub start: usize,
    pub end: usize,
}

impl Entry {
    pub fn apply(
        &self,
        doc: &mut Document,
        at: Selection,
        text: &str,
        size: (u32, u32),
        delete: bool,
    ) -> Result<()> {
        if !self.editable {
            return Err("읽기 전용 개체입니다.".into());
        }
        let Selection {
            section: s,
            paragraph: p,
            path,
            start,
            end,
        } = at;
        if self.kind != Kind::Memo && !path.is_empty() {
            return Err("본문 문단을 선택하세요.".into());
        }
        doc.edit(|core| {
            if delete {
                let id = self.id.ok_or("삭제할 개체를 선택하세요.")?;
                match self.kind {
                    Kind::Equation => {
                        core.delete_equation_control_native(s, p, id)?;
                    }
                    Kind::Shape(_) => {
                        core.delete_shape_control_native(s, p, id)?;
                    }
                    Kind::Memo => {
                        core.remove_memo(id as u32).map_err(|error| error.message)?;
                    }
                }
                return Ok(());
            }
            match self.kind {
                Kind::Equation => {
                    if text.trim().is_empty() {
                        return Err("수식을 입력하세요.".into());
                    }
                    if let Some(index) = self.id {
                        core.set_equation_properties_native(
                            s,
                            p,
                            index,
                            None,
                            None,
                            &json!({"script": text}).to_string(),
                        )?;
                    } else {
                        core.insert_equation_native(s, p, start, text, 1000, 0)?;
                    }
                }
                Kind::Memo => {
                    if let Some(id) = self.id {
                        core.set_memo_text(id as u32, text)
                            .map_err(|error| error.message)?;
                    } else {
                        let author = std::env::var("USERNAME").unwrap_or_else(|_| "HOP RT".into());
                        if path.is_empty() {
                            core.insert_memo_at(s, p, start, end, &author, text)
                                .map_err(|error| error.message)?;
                        } else {
                            core.insert_memo_by_path(s, p, path, start, end, &author, text)
                                .map_err(|error| error.message)?;
                        }
                    }
                }
                Kind::Shape(kind) => {
                    let (w, h) = size;
                    if !(1..=32000).contains(&w) || !(1..=32000).contains(&h) {
                        return Err("너비와 높이는 1~32000 pt 범위입니다.".into());
                    }
                    if let Some(index) = self.id {
                        let mut props = json!({});
                        if w != self.width {
                            props["width"] = (w * 100).into();
                        }
                        if h != self.height {
                            props["height"] = (h * 100).into();
                        }
                        core.set_shape_properties_native(s, p, index, &props.to_string())?;
                    } else {
                        core.create_shape_control_native(
                            s,
                            p,
                            start,
                            w * 100,
                            h * 100,
                            0,
                            0,
                            true,
                            "Square",
                            kind,
                            false,
                            false,
                            &[],
                        )?;
                    }
                }
            }
            Ok(())
        })
    }
}

pub fn check() -> Result<()> {
    let mut doc = Document::blank()?;
    doc.replace(0, 0, &[], "한글 편집")?;
    let path = vec![];
    let at = || Selection {
        section: 0,
        paragraph: 0,
        path: &path,
        start: 0,
        end: 2,
    };
    for (kind, text) in [
        (Kind::Memo, "테스트 메모"),
        (Kind::Equation, "a over b"),
        (Kind::Shape("ellipse"), ""),
    ] {
        Entry::new(kind, "").apply(&mut doc, at(), text, (30, 20), false)?;
    }
    for filename in ["sample.hwp", "sample.hwpx"] {
        let (saved, _) = doc.serialize(std::path::Path::new(filename))?;
        let mut copy = Document::load(&saved)?;
        let items = entries(&copy, 0, 0, &path)?;
        if items.iter().any(|item| item.label.is_empty()) {
            return Err("개체 이름을 찾을 수 없습니다.".into());
        }
        let eq = items
            .iter()
            .find(|x| x.text == "a over b")
            .ok_or("missing equation")?;
        eq.apply(&mut copy, at(), "x + y", (0, 0), false)?;
        let memo = items
            .iter()
            .find(|x| x.text == "테스트 메모")
            .ok_or("missing memo")?;
        memo.apply(&mut copy, at(), "수정", (0, 0), false)?;
        let shape = items
            .iter()
            .find(|x| matches!(x.kind, Kind::Shape(_)) && x.id.is_some())
            .ok_or("missing shape")?;
        shape.apply(&mut copy, at(), "", (60, 40), false)?;
        let items = entries(&copy, 0, 0, &path)?;
        if !items.iter().any(|x| x.text == "x + y")
            || !items.iter().any(|x| x.text == "수정")
            || !items.iter().any(|x| x.width == 60 && x.height == 40)
        {
            return Err("수식, 도형 또는 메모 변경 내용을 확인할 수 없습니다.".into());
        }
    }
    Ok(())
}
