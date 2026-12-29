#include <gcrypt.h>
#include <gpg-error.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/random.h>
#include <errno.h>
static gpgrt_lock_t lock = GPGRT_LOCK_INITIALIZER;
static unsigned count=0;
static void* worker(void *arg) { (void)arg; for(unsigned i=0;i<1000;i++){if(gpgrt_lock_lock(&lock))return (void*)1;++count;if(gpgrt_lock_unlock(&lock))return (void*)2;}return 0; }
int main(void) {
 if(!gcry_check_version(GCRYPT_VERSION))return 1;
 const unsigned char expected_sha[]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
 unsigned char digest[32]={0};gcry_md_hash_buffer(GCRY_MD_SHA256,digest,"abc",3);
 if(memcmp(digest,expected_sha,32))return 2;puts("GCRYPT_NATIVE_SHA256_PASS");
 const unsigned char key[16]={0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f};
 const unsigned char plain[16]={0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff};
 const unsigned char expected_cipher[16]={0x69,0xc4,0xe0,0xd8,0x6a,0x7b,0x04,0x30,0xd8,0xcd,0xb7,0x80,0x70,0xb4,0xc5,0x5a};
 unsigned char cipher[16]={0},decoded[16]={0};gcry_cipher_hd_t hd;
 if(gcry_cipher_open(&hd,GCRY_CIPHER_AES128,GCRY_CIPHER_MODE_ECB,0)||gcry_cipher_setkey(hd,key,16)||gcry_cipher_encrypt(hd,cipher,16,plain,16)||memcmp(cipher,expected_cipher,16)||gcry_cipher_decrypt(hd,decoded,16,cipher,16)||memcmp(decoded,plain,16))return 3;
 gcry_cipher_close(hd);puts("GCRYPT_NATIVE_AES128_KAT_PASS");
 pthread_t t1,t2;void* r1=0,*r2=0;
 if(pthread_create(&t1,0,worker,0)||pthread_create(&t2,0,worker,0)||pthread_join(t1,&r1)||pthread_join(t2,&r2)||r1||r2||count!=2000)return 4;
 if(gpgrt_lock_destroy(&lock))return 5;puts("GPG_ERROR_NATIVE_LOCK_2000_PASS");
 return 0;
}
