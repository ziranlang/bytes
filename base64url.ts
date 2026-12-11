import { zx_bytes_decode_base64url, zx_bytes_encode_base64url } from "./bytes.c";

export const encodeBase64Url = zx_bytes_encode_base64url as (
  bytes: number[]
) => string | undefined;
export const decodeBase64Url = zx_bytes_decode_base64url as (
  text: string,
  maximum: number
) => number[] | undefined;
