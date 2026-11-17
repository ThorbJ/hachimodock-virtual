/* mbedtls 3.6.4 配置：固件只用 base64 编解码和 SHA-256（mbedtls/base64.h、mbedtls/sha256.h）。 */
#pragma once
#define MBEDTLS_BASE64_C
#define MBEDTLS_SHA256_C
