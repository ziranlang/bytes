import { native } from "ziran/host";

// Canonical URL-safe Base64 without padding, as used by Mesh record envelopes.
export const encodeBase64Url: (bytes: number[]) => string | undefined = native(
  "bytes.encodeBase64Url"
);
export const decodeBase64Url: (text: string, maximum: number) => number[] | undefined =
  native("bytes.decodeBase64Url");
