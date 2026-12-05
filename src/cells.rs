use crate::adapter::DocumentCore;
use crate::document::Result;
use rhwp::model::{control::Control, paragraph::Paragraph};

pub type CellPath = Vec<(usize, usize, usize)>;

pub fn targets(core: &DocumentCore, section: usize, paragraph: usize) -> Vec<(String, CellPath)> {
    let mut choices = vec![("본문".to_owned(), Vec::new())];
    if let Some(para) = core
        .document()
        .sections
        .get(section)
        .and_then(|s| s.paragraphs.get(paragraph))
    {
        collect(para, "", &[], &mut choices);
    }
    choices
}

fn collect(
    para: &Paragraph,
    prefix: &str,
    path: &[(usize, usize, usize)],
    choices: &mut Vec<(String, CellPath)>,
) {
    for (ctrl, control) in para.controls.iter().enumerate() {
        let Control::Table(table) = control else {
            continue;
        };
        for (i, cell) in table.cells.iter().enumerate() {
            for (p, inner) in cell.paragraphs.iter().enumerate() {
                let label = format!(
                    "{prefix}표 {} · {}행 {}열 · 문단 {}",
                    ctrl + 1,
                    cell.row + 1,
                    cell.col + 1,
                    p + 1
                );
                let mut target = path.to_vec();
                target.push((ctrl, i, p));
                choices.push((label.clone(), target.clone()));
                collect(inner, &format!("{label} / "), &target, choices);
            }
        }
    }
}

pub fn resolve<'a>(
    core: &'a DocumentCore,
    sec: usize,
    para: usize,
    path: &[(usize, usize, usize)],
) -> Result<&'a Paragraph> {
    let mut p = core
        .document()
        .sections
        .get(sec)
        .and_then(|s| s.paragraphs.get(para))
        .ok_or("문단을 찾을 수 없습니다.")?;
    for &(control, cell, index) in path {
        let Some(Control::Table(table)) = p.controls.get(control) else {
            return Err("표를 찾을 수 없습니다.".into());
        };
        p = table
            .cells
            .get(cell)
            .and_then(|c| c.paragraphs.get(index))
            .ok_or("셀 문단을 찾을 수 없습니다.")?;
    }
    Ok(p)
}
