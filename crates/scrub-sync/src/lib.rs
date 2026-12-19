//! scrub-sync: live document sync between devices (operational transformation, pairing, TLS transport).
//! Protocol and design: docs/SYNC.md.

pub mod b64;
pub mod client;
pub mod client_state;
pub mod docs;
pub mod host;
pub mod net;
pub mod ot;
pub mod pair;
pub mod tls;
