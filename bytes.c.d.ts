export declare function zx_bytes_valid(bytes: number[]): boolean;

export declare function zx_bytes_encode_hex(bytes: number[]): string;

export declare function zx_bytes_is_hex(text: string, length: number): boolean;

export declare function zx_bytes_decode_hex(text: string): number[] | undefined;

export declare function zx_bytes_encode_base64url(bytes: number[]): string | undefined;

export declare function zx_bytes_decode_base64url(
  text: string,
  maximum: number
): number[] | undefined;
