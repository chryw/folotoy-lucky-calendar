// main/lc_blufi_security.h — BLUFI DH/AES security callbacks, adapted from the
// demo/blufi-provisioning branch (commit c5fd015).
#pragma once

#include <stdbool.h>
#include <stdint.h>

void lc_blufi_negotiate(uint8_t *data, int len, uint8_t **output_data,
                        int *output_len, bool *need_free);
int lc_blufi_encrypt(uint8_t iv8, uint8_t *data, int len);
int lc_blufi_decrypt(uint8_t iv8, uint8_t *data, int len);
uint16_t lc_blufi_checksum(uint8_t iv8, uint8_t *data, int len);
int lc_blufi_security_init(void);
void lc_blufi_security_deinit(void);
