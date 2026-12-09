import { native } from "ziran/host";

export const encodeHex: (bytes: number[]) => string = native("bytes.encodeHex");
export const isHex: (text: string, length: number) => boolean = native("bytes.isHex");
export const decodeHex: (text: string) => number[] | undefined =
  native("bytes.decodeHex");
