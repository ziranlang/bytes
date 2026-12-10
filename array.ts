import { native } from "ziran";

// Byte arrays use ordinary numbers in every ZX host.
export const validBytes: (bytes: number[]) => boolean = native("bytes.validBytes");
