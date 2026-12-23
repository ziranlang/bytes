import { zx_buffer_constructor } from "./buffer.c";

export type BufferEncoding =
  "utf8" | "utf-8" | "latin1" | "binary" | "hex" | "base64" | "ascii";

/** A Uint8Array with Node's text conversions and integer reads. */
export interface Buffer extends Uint8Array {
  toString(encoding?: BufferEncoding, start?: number, end?: number): string;
  subarray(start?: number, end?: number): Buffer;
  /** Shares the memory, as in Node. */
  slice(start?: number, end?: number): Buffer & Uint8Array<ArrayBuffer>;
  map(
    make: (value: number, index: number, bytes: this) => number,
    receiver?: unknown
  ): Buffer & Uint8Array<ArrayBuffer>;
  filter(
    keep: (value: number, index: number, bytes: this) => unknown,
    receiver?: unknown
  ): Buffer & Uint8Array<ArrayBuffer>;
  readUInt32BE(offset?: number): number;
}

export interface BufferConstructor {
  from: {
    (text: string, encoding?: BufferEncoding): Buffer;
    (storage: ArrayBufferLike, byteOffset?: number, length?: number): Buffer;
    (bytes: ArrayLike<number>): Buffer;
  };
  alloc(size: number): Buffer;
  concat(list: Uint8Array[], totalLength?: number): Buffer;
  byteLength(value: string | Uint8Array, encoding?: BufferEncoding): number;
  isBuffer(value: unknown): value is Buffer;
}

export const Buffer = zx_buffer_constructor() as BufferConstructor;
