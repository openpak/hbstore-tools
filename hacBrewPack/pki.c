#include <stdio.h>
#include <string.h>
#include "aes.h"
#include "pki.h"

/* Retail RSA public moduli intentionally omitted; zero-initialized. */
static const hbp_keyset_t nca_keys_retail = {0};

static void generate_kek(unsigned char *dst, const unsigned char *src, const unsigned char *master_key, const unsigned char *kek_seed, const unsigned char *key_seed)
{
    unsigned char kek[0x10];
    unsigned char src_kek[0x10];
    aes_ctx_t *master_ctx = new_aes_ctx(master_key, 0x10, AES_MODE_ECB);
    aes_decrypt(master_ctx, kek, kek_seed, 0x10);
    free_aes_ctx(master_ctx);

    aes_ctx_t *kek_ctx = new_aes_ctx(kek, 0x10, AES_MODE_ECB);
    aes_decrypt(kek_ctx, src_kek, src, 0x10);
    free_aes_ctx(kek_ctx);

    if (key_seed != NULL)
    {
        aes_ctx_t *key_ctx = new_aes_ctx(src_kek, 0x10, AES_MODE_ECB);
        aes_decrypt(key_ctx, dst, key_seed, 0x10);
        free_aes_ctx(key_ctx);
    }
    else
    {
        memcpy(dst, src_kek, 0x10);
    }
}
void pki_derive_keys(hbp_keyset_t *keyset) {
    unsigned char zeroes[0x100];
    unsigned char cmac[0x10];
    memset(zeroes, 0, 0x100);
    memset(cmac, 0, 0x10);
    /* Derive keys as necessary. */
    for (unsigned int i = 0; i < 0x6; i++) {
        /* Start by deriving keyblob keys. */
        if (memcmp(&keyset->secure_boot_key, zeroes, 0x10) == 0) {
            continue;
        }
        if (memcmp(&keyset->tsec_key, zeroes, 0x10) == 0) {
            continue;
        }
        if (memcmp(&keyset->keyblob_key_sources[i], zeroes, 0x10) == 0) {
            continue;
        }
        aes_ctx_t *sbk_ctx = new_aes_ctx(keyset->secure_boot_key, 0x10, AES_MODE_ECB);
        aes_ctx_t *tsec_ctx = new_aes_ctx(keyset->tsec_key, 0x10, AES_MODE_ECB);
        aes_decrypt(tsec_ctx, &keyset->keyblob_keys[i], &keyset->keyblob_key_sources[i], 0x10);
        aes_decrypt(sbk_ctx, &keyset->keyblob_keys[i], &keyset->keyblob_keys[i], 0x10);
        free_aes_ctx(tsec_ctx);
        free_aes_ctx(sbk_ctx);
        if (memcmp(keyset->keyblob_mac_key_source, zeroes, 0x10) == 0) {
            continue;
        }
        aes_ctx_t *mac_gen_ctx = new_aes_ctx(&keyset->keyblob_keys[i], 0x10, AES_MODE_ECB);
        aes_decrypt(mac_gen_ctx, &keyset->keyblob_mac_keys[i], keyset->keyblob_mac_key_source, 0x10);
        free_aes_ctx(mac_gen_ctx);
    }
    for (unsigned int i = 0; i < 0x6; i++) {
        /* Then we decrypt keyblobs. */
        if (memcmp(&keyset->keyblob_keys[i], zeroes, 0x10) == 0) {
            continue;
        }
        if (memcmp(&keyset->keyblob_mac_keys[i], zeroes, 0x10) == 0) {
            continue;
        }    
        if (memcmp(&keyset->encrypted_keyblobs[i], zeroes, 0xB0) == 0) {
            continue;
        }
        aes_calculate_cmac(cmac, &keyset->encrypted_keyblobs[i][0x10], 0xA0, keyset->keyblob_mac_keys[i]);
        if (memcmp(cmac, &keyset->encrypted_keyblobs[i][0], 0x10) != 0) {
            fprintf(stderr, "[ WARN ] Keyblob MAC %02x is invalid. Are SBK/TSEC key correct?\n", i);
            continue;
        }
        aes_ctx_t *keyblob_ctx = new_aes_ctx(&keyset->keyblob_keys[i], 0x10, AES_MODE_CTR);
        aes_setiv(keyblob_ctx, &keyset->encrypted_keyblobs[i][0x10], 0x10);
        aes_decrypt(keyblob_ctx, &keyset->keyblobs[i], &keyset->encrypted_keyblobs[i][0x20], sizeof(keyset->keyblobs[i]));
        free_aes_ctx(keyblob_ctx);
	}
    for (unsigned int i = 0; i < 0x6; i++) {
        /* Set package1 key as relevant. */
        if (memcmp(keyset->keyblobs[i] + 0x80, zeroes, 0x10) != 0) {
            memcpy(&keyset->package1_keys[i], &keyset->keyblobs[i][0x80], 0x10);
        }
        /* Set master kek as relevant. */
        if (memcmp(keyset->keyblobs[i] + 0x00, zeroes, 0x10) != 0) {
            memcpy(&keyset->master_keks[i], &keyset->keyblobs[i][0x00], 0x10);
        }
    }
    for (unsigned int i = 0x6; i < 0x20; i++) {
        /* Derive new 6.2.0+ keks. */
        if (memcmp(keyset->tsec_auth_signatures[i-6], zeroes, 0x10) == 0) {
            continue;
        }
        
        /* Derive TSEC root key. */
        if (memcmp(keyset->tsec_root_kek, zeroes, 0x10) != 0) {
            aes_ctx_t *tsec_root_ctx = new_aes_ctx(keyset->tsec_root_kek, 0x10, AES_MODE_ECB);
            aes_encrypt(tsec_root_ctx, keyset->tsec_root_keys[i-6], keyset->tsec_auth_signatures[i-6], 0x10);
            free_aes_ctx(tsec_root_ctx);
        }
        
        /* Derive package1 MAC key */
        if (memcmp(keyset->package1_mac_kek, zeroes, 0x10) != 0) {
            aes_ctx_t *pk11_mac_ctx = new_aes_ctx(keyset->package1_mac_kek, 0x10, AES_MODE_ECB);
            aes_encrypt(pk11_mac_ctx, keyset->package1_mac_keys[i], keyset->tsec_auth_signatures[i-6], 0x10);
            free_aes_ctx(pk11_mac_ctx);
        }
        
        /* Derive package1 key */
        if (memcmp(keyset->package1_kek, zeroes, 0x10) != 0) {
            aes_ctx_t *pk11_ctx = new_aes_ctx(keyset->package1_kek, 0x10, AES_MODE_ECB);
            aes_encrypt(pk11_ctx, keyset->package1_keys[i], keyset->tsec_auth_signatures[i-6], 0x10);
            free_aes_ctx(pk11_ctx);
        }
    }
    for (unsigned int i = 0x6; i < 0x20; i++) {
        /* Do new keygen for 6.2.0+. */
        if (memcmp(keyset->tsec_root_keys[i-6], zeroes, 0x10) == 0) {
            continue;
        }
        if (memcmp(keyset->master_kek_sources[i], zeroes, 0x10) == 0) {
            continue;
        }
        
        aes_ctx_t *tsec_root_ctx = new_aes_ctx(keyset->tsec_root_keys[i-6], 0x10, AES_MODE_ECB);
        aes_decrypt(tsec_root_ctx, keyset->master_keks[i], keyset->master_kek_sources[i], 0x10);
        free_aes_ctx(tsec_root_ctx);
    }
    for (unsigned int i = 0; i < 0x20; i++) {
        /* Then we derive master keys. */
        if (memcmp(keyset->master_key_source, zeroes, 0x10) == 0) {
            continue;
        } 
        /* We need a non-zero master kek. */
        if (memcmp(keyset->master_keks[i], zeroes, 0x10) == 0) {
            continue;
        } 
        
        /* Derive Master Keys. */
        aes_ctx_t *master_gen_ctx = new_aes_ctx(&keyset->master_keks[i], 0x10, AES_MODE_ECB);
        aes_decrypt(master_gen_ctx, &keyset->master_keys[i], keyset->master_key_source, 0x10);
        free_aes_ctx(master_gen_ctx);
    }
    for (unsigned int i = 0; i < 0x20; i++) {
        if (memcmp(&keyset->master_keys[i], zeroes, 0x10) == 0) {
            continue;
        }
        
        aes_ctx_t *master_ctx = new_aes_ctx(&keyset->master_keys[i], 0x10, AES_MODE_ECB);
        
        /* Derive Key Area Encryption Keys */
        if (memcmp(keyset->key_area_key_application_source, zeroes, 0x10) != 0) {
            generate_kek(keyset->key_area_keys[i][0], keyset->key_area_key_application_source, keyset->master_keys[i], keyset->aes_kek_generation_source, keyset->aes_key_generation_source);
        }
        if (memcmp(keyset->key_area_key_ocean_source, zeroes, 0x10) != 0) {
            generate_kek(keyset->key_area_keys[i][1], keyset->key_area_key_ocean_source, keyset->master_keys[i], keyset->aes_kek_generation_source, keyset->aes_key_generation_source);
        }
        if (memcmp(keyset->key_area_key_system_source, zeroes, 0x10) != 0) {
            generate_kek(keyset->key_area_keys[i][2], keyset->key_area_key_system_source, keyset->master_keys[i], keyset->aes_kek_generation_source, keyset->aes_key_generation_source);
        }
        
        /* Derive Titlekek */
        if (memcmp(keyset->titlekek_source, zeroes, 0x10) != 0) {
            aes_decrypt(master_ctx, &keyset->titlekeks[i], keyset->titlekek_source, 0x10);
        }
        
        /* Derive Package2 Key */
        if (memcmp(keyset->package2_key_source, zeroes, 0x10) != 0) {
            aes_decrypt(master_ctx, &keyset->package2_keys[i], keyset->package2_key_source, 0x10);
        }
        
        /* Derive Header Key */
        if (i == 0 && memcmp(keyset->header_kek_source, zeroes, 0x10) != 0 && memcmp(keyset->header_key_source, zeroes, 0x20) != 0) {
            unsigned char header_kek[0x10];
            generate_kek(header_kek, keyset->header_kek_source, keyset->master_keys[i], keyset->aes_kek_generation_source, keyset->aes_key_generation_source);
            aes_ctx_t *header_ctx = new_aes_ctx(header_kek, 0x10, AES_MODE_ECB);
            aes_decrypt(header_ctx, keyset->header_key, keyset->header_key_source, 0x20);
            free_aes_ctx(header_ctx);
        }
        
        /* Derive SD Card Key */
        if (i == 0 && memcmp(keyset->sd_card_kek_source, zeroes, 0x10) != 0) {
            unsigned char sd_kek[0x10];
            generate_kek(sd_kek, keyset->sd_card_kek_source, keyset->master_keys[i], keyset->aes_kek_generation_source, keyset->aes_key_generation_source);
            aes_ctx_t *sd_ctx = new_aes_ctx(sd_kek, 0x10, AES_MODE_ECB);

            for (unsigned int k = 0; k < 2; k++) {
                if (memcmp(keyset->sd_card_key_sources[k], zeroes, 0x20) != 0) {
                    aes_decrypt(sd_ctx, keyset->sd_card_keys[k], keyset->sd_card_key_sources[k], 0x20);
                }
            }
            
            free_aes_ctx(sd_ctx);
        }
        
        free_aes_ctx(master_ctx);
    }

}

void pki_initialize_keyset(hbp_keyset_t *keyset)
{

    memcpy(keyset, &nca_keys_retail, sizeof(*keyset));
    pki_derive_keys(keyset);
}
