//! scrub driver: CLI, toolchain management, compile cache, run orchestration, sessions and the `serve` sidecar.

pub mod cache;
pub mod catalog;
pub mod charts;
pub mod cli;
pub mod compile;
pub mod config;
pub mod cppdiag;
pub mod data;
pub mod env;
pub mod events;
pub mod notebook;
pub mod paths;
pub mod proc;
pub mod pty;
pub mod python;
pub mod results;
pub mod run;
pub mod serve;
pub mod session;
pub mod toolchain;
pub mod util;
pub mod watch;
