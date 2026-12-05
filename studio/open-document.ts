import { WindowsFile } from './rt-file-pickers';

// Explorer passes a single file to HOP.exe. Its launch URL contains a one-use
// token for that open handle. Delegate parsing and editing to HOP itself.
export async function openLaunchDocument(
  loadFile: (file: File, options?: { fileHandle?: WindowsFile }) => Promise<boolean>,
): Promise<void> {
  const token = new URLSearchParams(location.hash.slice(1)).get('open');
  if (!token || !/^[0-9a-f]{32}$/i.test(token)) return;
  history.replaceState(null, '', location.pathname + location.search);
  const response = await fetch('/open/' + token, { cache: 'no-store' });
  if (!response.ok) throw new Error('탐색기에서 선택한 문서를 열 수 없습니다.');
  const name = decodeURIComponent(response.headers.get('X-HOP-Filename') || '');
  const key = response.headers.get('X-HOP-File-Key');
  const fileHandle = key && /^[0-9a-f]{32}$/.test(key) ? new WindowsFile(key, name) : undefined;
  await loadFile(new File([await response.blob()], name), { fileHandle });
}
