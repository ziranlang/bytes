import { zx_bytes_decode_hex, zx_bytes_encode_hex, zx_bytes_is_hex } from "./bytes.c";

export const encodeHex = zx_bytes_encode_hex as (bytes: number[]) => string;
export const isHex = zx_bytes_is_hex as (text: string, length: number) => boolean;
export const decodeHex = zx_bytes_decode_hex as (text: string) => number[] | undefined;
