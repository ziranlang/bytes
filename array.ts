import { native } from "ziran/host";

// Byte arrays use ordinary numbers in every ZX host.
export const validBytes: (bytes: number[]) => boolean = native("bytes.validBytes");
