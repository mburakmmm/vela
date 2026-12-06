/* TypeScript declarations for Vela Frontend SDK (Vela Wire 1) */

export interface InvokeOptions {
  signal?: AbortSignal;
  timeoutMs?: number;
}

export interface WindowApi {
  startDrag(opts?: InvokeOptions): Promise<unknown>;
  setTitle(title: string, opts?: InvokeOptions): Promise<unknown>;
  setBounds(x: number, y: number, width: number, height: number, opts?: InvokeOptions): Promise<unknown>;
  close(opts?: InvokeOptions): Promise<unknown>;
  openDevtools(opts?: InvokeOptions): Promise<unknown>;
}

export interface FsApi {
  readText(path: string, opts?: InvokeOptions): Promise<{ path: string; content: string }>;
  writeText(path: string, content: string, opts?: InvokeOptions): Promise<{ path: string; bytes_written: number }>;
  listDir(path: string, opts?: InvokeOptions): Promise<{ path: string; entries: string[] }>;
  mkdir(path: string, opts?: InvokeOptions): Promise<{ path: string; created: boolean }>;
  remove(path: string, recursive?: boolean, opts?: InvokeOptions): Promise<{ path: string; removed: boolean }>;
  rename(from: string, to: string, opts?: InvokeOptions): Promise<{ from: string; to: string; renamed: boolean }>;
  exists(path: string, opts?: InvokeOptions): Promise<{ path: string; exists: boolean; is_dir: boolean }>;
}

export interface DialogApi {
  openFile(options?: { title?: string; multiple?: boolean }, opts?: InvokeOptions): Promise<{ paths: string[] }>;
  openFolder(options?: { title?: string }, opts?: InvokeOptions): Promise<{ path: string }>;
  saveFile(options?: { title?: string; default_name?: string }, opts?: InvokeOptions): Promise<{ path: string }>;
  message(options?: { title?: string; body?: string; kind?: string }, opts?: InvokeOptions): Promise<{ confirmed: boolean }>;
}

export interface ClipboardApi {
  readText(opts?: InvokeOptions): Promise<{ text: string }>;
  writeText(text: string, opts?: InvokeOptions): Promise<{ written: boolean }>;
}

export interface ShellApi {
  openUrl(url: string, opts?: InvokeOptions): Promise<{ validated_url: string }>;
  exec(program: string, args?: string[], opts?: InvokeOptions): Promise<{ status: number; stdout: string; stderr: string }>;
}

export interface NotificationApi {
  send(spec: { id?: string; title: string; body?: string; silent?: boolean }, opts?: InvokeOptions): Promise<{ sent: boolean; id: string }>;
}

export interface StoreApi {
  get(key: string, opts?: InvokeOptions): Promise<{ key: string; value: string }>;
  set(key: string, value: string, opts?: InvokeOptions): Promise<{ key: string; saved: boolean }>;
  delete(key: string, opts?: InvokeOptions): Promise<{ key: string; deleted: boolean }>;
}

export interface NativeUiEventPayload {
  window_id: string;
  raw?: string;
  paths?: string[];
  item_id?: string;
}

export interface EventsApi {
  subscribe<T = unknown>(eventName: string, handler: (data: T) => void): () => void;
  onWindowResized(handler: (ev: NativeUiEventPayload) => void): () => void;
  onWindowMoved(handler: (ev: NativeUiEventPayload) => void): () => void;
  onWindowFocused(handler: (ev: NativeUiEventPayload) => void): () => void;
  onWindowBlurred(handler: (ev: NativeUiEventPayload) => void): () => void;
  onFileDrop(handler: (ev: NativeUiEventPayload) => void): () => void;
  onMenuClick(handler: (ev: NativeUiEventPayload) => void): () => void;
  onTrayClick(handler: (ev: NativeUiEventPayload) => void): () => void;
  onShortcut(handler: (ev: NativeUiEventPayload) => void): () => void;
  onDeepLink(handler: (ev: { window_id: string; url: string }) => void): () => void;
  onSecondInstance(handler: (ev: { window_id: string; args: string }) => void): () => void;
}

export interface PtyApi {
  spawn(shellPath: string, cwd?: string, cols?: number, rows?: number, opts?: InvokeOptions): Promise<{ pty_id: number }>;
  write(ptyId: number, data: string, opts?: InvokeOptions): Promise<unknown>;
  read(ptyId: number, maxBytes?: number, opts?: InvokeOptions): Promise<{ data: string }>;
  resize(ptyId: number, cols: number, rows: number, opts?: InvokeOptions): Promise<unknown>;
  close(ptyId: number, opts?: InvokeOptions): Promise<unknown>;
}

export interface ChannelHandle {
  readonly id: string;
  close(): void;
}

export interface ChannelsApi {
  createChannel(channelId: string, onMessage: (frame: unknown) => void): ChannelHandle;
  invokeBinary<T = unknown>(command: string, bytes: Uint8Array | ArrayBuffer, extraArgs?: Record<string, unknown>, opts?: InvokeOptions): Promise<T>;
}

export interface UpdaterApi {
  check(opts?: InvokeOptions): Promise<{ update_available: boolean; current_seq: number }>;
  apply(opts?: InvokeOptions): Promise<unknown>;
}

export interface VelaSdk {
  readonly windowApi: WindowApi;
  readonly fsApi: FsApi;
  readonly dialogApi: DialogApi;
  readonly clipboardApi: ClipboardApi;
  readonly shellApi: ShellApi;
  readonly notificationApi: NotificationApi;
  readonly storeApi: StoreApi;
  readonly eventsApi: EventsApi;
  readonly ptyApi: PtyApi;
  readonly channelsApi: ChannelsApi;
  readonly updaterApi: UpdaterApi;
}

export declare const windowApi: WindowApi;
export declare const fsApi: FsApi;
export declare const dialogApi: DialogApi;
export declare const clipboardApi: ClipboardApi;
export declare const shellApi: ShellApi;
export declare const notificationApi: NotificationApi;
export declare const storeApi: StoreApi;
export declare const eventsApi: EventsApi;
export declare const ptyApi: PtyApi;
export declare const channelsApi: ChannelsApi;
export declare const updaterApi: UpdaterApi;

declare global {
  interface Window {
    readonly vela?: {
      invoke<T = unknown>(command: string, args?: Record<string, unknown>, options?: InvokeOptions): Promise<T>;
      invokeBinary<T = unknown>(command: string, bytes: Uint8Array | ArrayBuffer, extraArgs?: Record<string, unknown>, options?: InvokeOptions): Promise<T>;
      subscribe<T = unknown>(eventName: string, handler: (data: T) => void): () => void;
      createChannel(channelId: string, onMessage: (frame: unknown) => void): ChannelHandle;
    };
    readonly velaSdk?: VelaSdk;
  }
}
