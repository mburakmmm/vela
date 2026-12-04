// GENERATED FILE — DO NOT EDIT MANUALLY.
// Vela Wire 1 TypeScript Declarations (schema v1, namespace: multiwindow)

export interface InvokeOptions {
  signal?: AbortSignal;
  timeout?: number;
}

export interface NoteSaveArgs {
  title: string;
  revision: number;
  seq_id: string;
}

export interface NoteSaveResult {
  saved: boolean;
  seq_id: string;
}

export interface WindowStatusArgs {
}

export interface WindowStatusResult {
  active_windows: number;
  profile_id: string;
}

export interface VelaTypedClient {
  noteSave(args: NoteSaveArgs, options?: InvokeOptions): Promise<NoteSaveResult>;
  windowStatus(args: WindowStatusArgs, options?: InvokeOptions): Promise<WindowStatusResult>;
}
