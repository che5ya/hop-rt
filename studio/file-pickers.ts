// Adapt HOP's file handle API to the Windows common dialogs in the ARM32 host.
type PickerOptions = {
  suggestedName?: string;
  multiple?: boolean;
  types?: { accept: Record<string, string[]> }[];
};

async function request(path: string, body: Blob | string = ''): Promise<Response> {
  const response = await fetch('/rt-files/' + path, {
    method: 'POST',
    headers: { 'X-HOP-RT': '1', 'Content-Type': 'application/octet-stream' },
    body,
    cache: 'no-store',
  }).catch(() => {
    throw new DOMException('Windows 파일 작업 도중 연결이 끊겼습니다.', 'WindowsFileError');
  });
  if (response.status === 204) throw new DOMException('취소했습니다.', 'AbortError');
  if (!response.ok) {
    throw new DOMException('Windows에서 문서 파일을 처리할 수 없습니다 (' + response.status + ').', 'WindowsFileError');
  }
  return response;
}

export class WindowsFile {
  readonly kind = 'file';
  constructor(readonly key: string, readonly name: string) {}
  async getFile(): Promise<File> {
    const data = await (await request('read/' + this.key)).blob();
    return new File([data], this.name);
  }
  async createWritable() {
    let contents: Blob | undefined;
    return {
      write: async (data: Blob) => { contents = data; },
      close: async () => {
        if (!contents) throw new Error('저장할 문서가 없습니다.');
        await request('write/' + this.key, contents);
        contents = undefined;
      },
    };
  }
  async isSameEntry(other: WindowsFile) { return this.key === other.key; }
  async queryPermission(): Promise<'granted'> { return 'granted'; }
  async requestPermission(): Promise<'granted'> { return 'granted'; }
}

async function pick(kind: string, suggestedName = ''): Promise<WindowsFile> {
  const reply = await (await request('pick/' + kind, suggestedName)).text();
  const split = reply.indexOf('\n');
  const key = reply.slice(0, split);
  if (split !== 32 || !/^[0-9a-f]{32}$/.test(key)) throw new Error('잘못된 파일 응답입니다.');
  return new WindowsFile(key, reply.slice(split + 1));
}

export function installWindowsFilePickers(): void {
  if (location.hostname !== '127.0.0.1' || !new URLSearchParams(location.search).has('rt')) return;
  const originalOpen = Reflect.get(window, 'showOpenFilePicker');
  const originalSave = Reflect.get(window, 'showSaveFilePicker');
  Object.defineProperty(window, 'showOpenFilePicker', {
    configurable: true,
    value: (options: PickerOptions = {}) => {
      const accepted = options.types?.flatMap(type => Object.values(type.accept).flat()) ?? [];
      if (!options.multiple && accepted.includes('.hwp')) {
        return pick(accepted.includes('.pdf') ? 'open-pdf' : 'open').then(file => [file]);
      }
      return originalOpen.call(window, options);
    },
  });
  Object.defineProperty(window, 'showSaveFilePicker', {
    configurable: true,
    value: (options: PickerOptions = {}) => {
      const name = options.suggestedName ?? '';
      const extension = name.match(/\.(hwp|hwpx|hml)$/i)?.[1];
      return extension ? pick(extension.toLowerCase(), name) : originalSave.call(window, options);
    },
  });
}
