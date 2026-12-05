// Validate a document saved through HOP Studio's actual editing controls.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [modulePath, wasmPath, documentPath, expectedSecondCell] = process.argv.slice(2);
const { initSync, HwpDocument } = await import(pathToFileURL(path.resolve(modulePath)));
initSync({ module: fs.readFileSync(wasmPath) });

function check(document) {
  const matches = JSON.parse(document.searchAllText('서피스 표 편집', true, true));
  assert.equal(matches.length, 1);
  const { sec, cellContext } = matches[0];
  const { parentPara, ctrlIdx, cellIdx, cellPara } = cellContext;
  assert.equal(cellIdx, 0);
  const dimensions = JSON.parse(document.getTableDimensions(sec, parentPara, ctrlIdx));
  assert.deepEqual(dimensions, { rowCount: 2, colCount: 2, cellCount: 4 });
  const style = JSON.parse(document.getCellCharPropertiesAt(sec, parentPara, ctrlIdx, cellIdx, cellPara, 0));
  assert.equal(style.bold, true);
  const page = JSON.parse(document.getPageLayerTree(0));
  assert.ok(page.root.children.length > 0);
  assert.ok(page.textSources.some(source => source.text.includes('서피스 표 편집')));
  assert.match(document.renderPageSvg(0), /<svg\b/);
  return [sec, parentPara, ctrlIdx];
}

const document = new HwpDocument(fs.readFileSync(documentPath));
const cell = check(document);
if (expectedSecondCell) {
  const saved = JSON.parse(document.searchAllText(expectedSecondCell, true, true));
  assert.equal(saved.length, 1);
  assert.equal(saved[0].cellContext.cellIdx, 1);
}
document.insertTextInCell(...cell, 1, 0, 0, '두 번째 셀');
for (const [format, bytes] of [['HWP', document.exportHwp()], ['HWPX', document.exportHwpx()]]) {
  const reopened = new HwpDocument(bytes);
  check(reopened);
  const matches = JSON.parse(reopened.searchAllText('두 번째 셀', true, true));
  assert.equal(matches.length, 1);
  assert.equal(matches[0].cellContext.cellIdx, 1);
  reopened.free();
  console.log(process.platform, process.arch, format, bytes.length, 'bytes, both cells and formatting verified');
}
document.free();
