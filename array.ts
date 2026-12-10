import { native } from "ziran";

// Byte arrays use ordinary numbers in every host.
export const validBytes: (bytes: number[]) => boolean = native("bytes.validBytes");
