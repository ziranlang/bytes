import { zx_bytes_valid } from "./bytes.c";

export const validBytes = zx_bytes_valid as (bytes: number[]) => boolean;
