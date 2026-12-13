export interface TextEncoder {
  readonly encoding: string;
  encode(input?: string): Uint8Array;
  encodeInto(
    source: string,
    destination: Uint8Array
  ): { read: number; written: number };
}

export interface TextDecoder {
  readonly encoding: string;
  readonly fatal: boolean;
  readonly ignoreBOM: boolean;
  decode(input?: Uint8Array | ArrayBuffer, options?: { stream?: boolean }): string;
}
