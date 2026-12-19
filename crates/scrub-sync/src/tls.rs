//! TLS identity of a host and the pinned verification a device does.
//!
//! The host makes one self-signed certificate on first use and keeps it, so its fingerprint (and every pairing made
//! against it) stays valid across restarts. Devices do not trust a certificate authority: the pairing link carries the
//! fingerprint and the device accepts exactly that certificate and nothing else.

use rustls::client::danger::{HandshakeSignatureValid, ServerCertVerified, ServerCertVerifier};
use rustls::crypto::{CryptoProvider, WebPkiSupportedAlgorithms};
use rustls::pki_types::pem::PemObject;
use rustls::pki_types::{CertificateDer, PrivateKeyDer, ServerName, UnixTime};
use rustls::{ClientConfig, Error as TlsError, ServerConfig, SignatureScheme};
use sha2::{Digest, Sha256};
use std::path::Path;
use std::sync::Arc;

pub struct Identity {
    pub cert: CertificateDer<'static>,
    pub key: PrivateKeyDer<'static>,
    /// SHA-256 of the certificate, lower-case hex.
    pub fp: String,
}

#[allow(deprecated)] // the post-quantum note does not apply: pairing uses TLS 1.3 with a pinned certificate
pub fn provider() -> Arc<CryptoProvider> {
    Arc::new(rustls::crypto::ring::default_provider())
}

pub fn fingerprint(der: &[u8]) -> String {
    crate::pair::hex(&Sha256::digest(der))
}

/// Loads the host identity from `dir` or makes (and stores) a new one.
pub fn load_or_create(dir: &Path) -> Result<Identity, String> {
    let cert_pem = dir.join("host-cert.pem");
    let key_pem = dir.join("host-key.pem");
    if let (Ok(c), Ok(k)) = (std::fs::read(&cert_pem), std::fs::read(&key_pem)) {
        if let (Ok(cert), Ok(key)) = (CertificateDer::from_pem_slice(&c), PrivateKeyDer::from_pem_slice(&k)) {
            let fp = fingerprint(cert.as_ref());
            return Ok(Identity { cert, key, fp });
        }
    }
    let key_pair = rcgen::KeyPair::generate_for(&rcgen::PKCS_ECDSA_P256_SHA256).map_err(|e| format!("cannot make a key: {e}"))?;
    let mut params = rcgen::CertificateParams::new(vec!["scrub-host".to_string()]).map_err(|e| format!("cannot make a certificate: {e}"))?;
    params.distinguished_name.push(rcgen::DnType::CommonName, "Scrub host");
    params.not_before = rcgen::date_time_ymd(2024, 1, 1);
    params.not_after = rcgen::date_time_ymd(2099, 12, 31);
    let cert = params.self_signed(&key_pair).map_err(|e| format!("cannot sign the certificate: {e}"))?;
    std::fs::create_dir_all(dir).map_err(|e| format!("cannot create {}: {e}", dir.display()))?;
    std::fs::write(&cert_pem, cert.pem()).map_err(|e| format!("cannot write {}: {e}", cert_pem.display()))?;
    std::fs::write(&key_pem, key_pair.serialize_pem()).map_err(|e| format!("cannot write {}: {e}", key_pem.display()))?;
    let der = cert.der().clone();
    let fp = fingerprint(der.as_ref());
    let key = PrivateKeyDer::try_from(key_pair.serialize_der()).map_err(|e| format!("bad key: {e}"))?;
    Ok(Identity { cert: der, key, fp })
}

pub fn server_config(id: &Identity) -> Result<Arc<ServerConfig>, String> {
    let cfg = ServerConfig::builder_with_provider(provider())
        .with_protocol_versions(&[&rustls::version::TLS13])
        .map_err(|e| e.to_string())?
        .with_no_client_auth()
        .with_single_cert(vec![id.cert.clone()], id.key.clone_key())
        .map_err(|e| format!("bad certificate: {e}"))?;
    Ok(Arc::new(cfg))
}

#[derive(Debug)]
struct Pinned {
    fp: Vec<u8>,
    algs: WebPkiSupportedAlgorithms,
}

impl ServerCertVerifier for Pinned {
    fn verify_server_cert(&self, end_entity: &CertificateDer<'_>, _inter: &[CertificateDer<'_>], _name: &ServerName<'_>, _ocsp: &[u8], _now: UnixTime) -> Result<ServerCertVerified, TlsError> {
        let got = Sha256::digest(end_entity.as_ref());
        if crate::pair::ct_eq(&got, &self.fp) {
            Ok(ServerCertVerified::assertion())
        } else {
            Err(TlsError::General("the host's certificate is not the one in the pairing link".into()))
        }
    }

    fn verify_tls12_signature(&self, message: &[u8], cert: &CertificateDer<'_>, dss: &rustls::DigitallySignedStruct) -> Result<HandshakeSignatureValid, TlsError> {
        rustls::crypto::verify_tls12_signature(message, cert, dss, &self.algs)
    }

    fn verify_tls13_signature(&self, message: &[u8], cert: &CertificateDer<'_>, dss: &rustls::DigitallySignedStruct) -> Result<HandshakeSignatureValid, TlsError> {
        rustls::crypto::verify_tls13_signature(message, cert, dss, &self.algs)
    }

    fn supported_verify_schemes(&self) -> Vec<SignatureScheme> {
        self.algs.supported_schemes()
    }
}

/// A client configuration that accepts only the certificate with this fingerprint (hex).
pub fn client_config(fp_hex: &str) -> Result<Arc<ClientConfig>, String> {
    let fp = crate::pair::unhex(fp_hex).filter(|b| b.len() == 32).ok_or("the certificate fingerprint is not valid")?;
    let prov = provider();
    let algs = prov.signature_verification_algorithms;
    let cfg = ClientConfig::builder_with_provider(prov)
        .with_protocol_versions(&[&rustls::version::TLS13])
        .map_err(|e| e.to_string())?
        .dangerous()
        .with_custom_certificate_verifier(Arc::new(Pinned { fp, algs }))
        .with_no_client_auth();
    Ok(Arc::new(cfg))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn identity_is_stable_across_loads() {
        let dir = tempfile::tempdir().unwrap();
        let a = load_or_create(dir.path()).unwrap();
        let b = load_or_create(dir.path()).unwrap();
        assert_eq!(a.fp, b.fp);
        assert_eq!(a.fp.len(), 64);
        assert!(server_config(&a).is_ok());
        assert!(client_config(&a.fp).is_ok());
        assert!(client_config("nothex").is_err());
    }
}
