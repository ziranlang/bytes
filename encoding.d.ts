// Generated from the ZX01 image descriptor table.
export interface UnicodeDecoded {
  ok: boolean;
  text: string;
  code: string;
  offset: number;
  length: number;
}

export interface TextDecoder {
  readonly encoding: string;
  readonly fatal: boolean;
  readonly ignoreBOM: boolean;
  decode: (arg0?: Uint8Array | Uint8Array, arg1?: { stream?: boolean }) => string;
}

export interface TextEncoder {
  readonly encoding: string;
  encode: (arg0?: string) => Uint8Array;
  encodeInto: (arg0: string, arg1: Uint8Array) => { read: number; written: number };
}

export declare function decodeUtf32(
  arg0: Uint8Array | number[],
  arg1: boolean
): UnicodeDecoded;

export declare function decodeUtf16(
  arg0: Uint8Array | number[],
  arg1: boolean
): UnicodeDecoded;

export declare const TextDecoder: {
  new (arg0?: string, arg1?: { fatal?: boolean; ignoreBOM?: boolean }): TextDecoder;
};
export declare const TextEncoder: { new (): TextEncoder };

export declare function decodeBase64(
  arg0: string,
  arg1: boolean,
  arg2: number
): number[] | null;

export declare function encodeBase64(
  arg0: number[] | Uint8Array,
  arg1: boolean
): string | null;
