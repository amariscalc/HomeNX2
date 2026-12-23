#pragma once
#include <ctime>
extern "C" {
#include <mbedtls/constant_time.h>
}
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/oid.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>

// One ephemeral certificate per pairing window. Socket ownership stays with FD.
struct PairTLS {
  mbedtls_ssl_config config;
  mbedtls_ssl_context session;
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context drbg;
  mbedtls_pk_context key;
  mbedtls_x509_crt cert;
  mbedtls_x509write_cert writer;
  mbedtls_mpi serial;
  mbedtls_net_context net;
  PairTLS() {
    mbedtls_ssl_config_init(&config);
    mbedtls_ssl_init(&session);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_pk_init(&key);
    mbedtls_x509_crt_init(&cert);
    mbedtls_x509write_crt_init(&writer);
    mbedtls_mpi_init(&serial);
    mbedtls_net_init(&net);
  }
  PairTLS(const PairTLS &) = delete;
  ~PairTLS() {
    mbedtls_ssl_free(&session);
    mbedtls_ssl_config_free(&config);
    mbedtls_x509write_crt_free(&writer);
    mbedtls_mpi_free(&serial);
    mbedtls_x509_crt_free(&cert);
    mbedtls_pk_free(&key);
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
  }
  static int seed(void *ctx, unsigned char *out, size_t size) {
#ifdef __SWITCH__
    (void)ctx;
    if (R_FAILED(csrngInitialize()))
      return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    Result result = csrngGetRandomBytes(out, size);
    csrngExit();
    return R_SUCCEEDED(result) ? 0 : MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
#else
    return mbedtls_entropy_func(ctx, out, size);
#endif
  }
  bool prepare(uint32_t ip, unsigned char (&random)[24],
               unsigned char (&digest)[32]) {
    auto rng = mbedtls_ctr_drbg_random;
    if (mbedtls_ctr_drbg_seed(&drbg, seed, &entropy, nullptr, 0) ||
        rng(&drbg, random, sizeof random) ||
        mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) ||
        mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), rng,
                            &drbg))
      return false;
    mbedtls_x509write_crt_set_version(&writer, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&writer, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&writer, &key);
    mbedtls_x509write_crt_set_issuer_key(&writer, &key);
    auto stamp = [](time_t t, char *dst) {
      auto utc = std::gmtime(&t);
      return utc && std::strftime(dst, 16, "%Y%m%d%H%M%S", utc) == 14;
    };
    char from[16], to[16];
    auto now = std::time(nullptr);
    // DER GeneralNames containing one IPv4 iPAddress, in network byte order.
    unsigned char san[] = {0x30, 6, 0x87, 4, 0, 0, 0, 0};
    std::memcpy(san + 4, &ip, 4);
    if (!stamp(now - 300, from) || !stamp(now + 900, to) ||
        mbedtls_mpi_lset(&serial, 1) ||
        mbedtls_x509write_crt_set_serial(&writer, &serial) ||
        mbedtls_x509write_crt_set_validity(&writer, from, to) ||
        mbedtls_x509write_crt_set_subject_name(&writer, "CN=HomeNX2") ||
        mbedtls_x509write_crt_set_issuer_name(&writer, "CN=HomeNX2") ||
        mbedtls_x509write_crt_set_extension(
            &writer, MBEDTLS_OID_SUBJECT_ALT_NAME,
            MBEDTLS_OID_SIZE(MBEDTLS_OID_SUBJECT_ALT_NAME), 0, san, sizeof san))
      return false;
    unsigned char der[1536];
    int n = mbedtls_x509write_crt_der(&writer, der, sizeof der, rng, &drbg);
    if (n <= 0 ||
#if MBEDTLS_VERSION_MAJOR >= 3
        mbedtls_sha256(der + sizeof der - n, n, digest, 0) ||
#else
        mbedtls_sha256_ret(der + sizeof der - n, n, digest, 0) ||
#endif
        mbedtls_x509_crt_parse_der(&cert, der + sizeof der - n, n) ||
        mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_SERVER,
                                    MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT))
      return false;
    mbedtls_ssl_conf_min_version(&config, MBEDTLS_SSL_MAJOR_VERSION_3,
                                 MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_rng(&config, rng, &drbg);
    return !mbedtls_ssl_conf_own_cert(&config, &cert, &key) &&
           !mbedtls_ssl_setup(&session, &config);
  }
  bool attach(int fd) {
    if (mbedtls_ssl_session_reset(&session))
      return false;
    net.fd = fd;
    mbedtls_ssl_set_bio(&session, &net, mbedtls_net_send, mbedtls_net_recv,
                        nullptr);
    return true;
  }
};
