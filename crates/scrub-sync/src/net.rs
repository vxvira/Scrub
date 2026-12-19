//! A TLS connection carrying newline-delimited JSON, usable from two threads at once.
//!
//! rustls' `StreamOwned` ties reading and writing to one owner. A device needs both at once (typing while events
//! arrive), so the TLS state sits behind a mutex and the socket is read *outside* that lock: the reader blocks on the
//! raw socket, then takes the lock only to feed the bytes in and to flush whatever TLS wants to send back. Writers
//! take the same lock, so the socket never sees interleaved records.

use rustls::Connection;
use std::io::{self, Read, Write};
use std::net::{Shutdown, TcpStream};
use std::sync::Mutex;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::Duration;

/// Longest accepted line. A file of 64 MB travels as base64 inside one line.
pub const MAX_LINE: usize = 256 * 1024 * 1024;

pub struct Link {
    conn: Mutex<Connection>,
    sock: TcpStream,
    closed: AtomicBool,
}

pub struct LinkReader {
    link: Arc<Link>,
    sock: TcpStream,
    plain: Vec<u8>,
    scanned: usize,
    eof: bool,
}

fn io_err(e: impl std::fmt::Display) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, e.to_string())
}

fn flush(c: &mut Connection, sock: &TcpStream) -> io::Result<()> {
    let mut w = sock;
    while c.wants_write() {
        c.write_tls(&mut w)?;
    }
    Ok(())
}

impl Link {
    /// Wraps a connected socket. Returns the shared handle and the (single) reader.
    pub fn new(sock: TcpStream, conn: Connection) -> io::Result<(Arc<Link>, LinkReader)> {
        sock.set_nodelay(true)?;
        let read_half = sock.try_clone()?;
        let link = Arc::new(Link { conn: Mutex::new(conn), sock, closed: AtomicBool::new(false) });
        {
            // a client has its first flight (ClientHello) to send; for a server this is a no-op
            let mut c = link.conn.lock().unwrap();
            flush(&mut c, &link.sock)?;
        }
        let reader = LinkReader { link: link.clone(), sock: read_half, plain: Vec::new(), scanned: 0, eof: false };
        Ok((link, reader))
    }

    /// Sends one line (the newline is added).
    pub fn send_line(&self, line: &str) -> io::Result<()> {
        if self.closed.load(Ordering::Relaxed) {
            return Err(io::Error::new(io::ErrorKind::BrokenPipe, "the connection is closed"));
        }
        let mut c = self.conn.lock().unwrap();
        let mut w = c.writer();
        w.write_all(line.as_bytes())?;
        w.write_all(b"\n")?;
        flush(&mut c, &self.sock)
    }

    pub fn is_closed(&self) -> bool {
        self.closed.load(Ordering::Relaxed)
    }

    pub fn peer(&self) -> String {
        self.sock.peer_addr().map(|a| a.to_string()).unwrap_or_default()
    }

    pub fn peer_ip(&self) -> Option<std::net::IpAddr> {
        self.sock.peer_addr().ok().map(|a| a.ip())
    }

    /// Ends the connection politely and wakes up a blocked reader.
    pub fn close(&self) {
        if self.closed.swap(true, Ordering::SeqCst) {
            return;
        }
        if let Ok(mut c) = self.conn.lock() {
            c.send_close_notify();
            let _ = flush(&mut c, &self.sock);
        }
        let _ = self.sock.shutdown(Shutdown::Both);
    }
}

impl LinkReader {
    pub fn set_timeout(&self, d: Option<Duration>) {
        let _ = self.sock.set_read_timeout(d);
    }

    /// The next line, `Ok(None)` when the peer closed the connection cleanly.
    pub fn read_line(&mut self) -> io::Result<Option<String>> {
        loop {
            if let Some(off) = self.plain[self.scanned..].iter().position(|b| *b == b'\n') {
                let end = self.scanned + off;
                let mut line: Vec<u8> = self.plain.drain(..=end).collect();
                self.scanned = 0;
                line.pop();
                if line.last() == Some(&b'\r') {
                    line.pop();
                }
                return Ok(Some(String::from_utf8(line).map_err(io_err)?));
            }
            self.scanned = self.plain.len();
            if self.plain.len() > MAX_LINE {
                return Err(io_err("a line is longer than the limit"));
            }
            if self.eof {
                return Ok(None);
            }
            let mut buf = [0u8; 32 * 1024];
            let n = match (&self.sock).read(&mut buf) {
                Ok(n) => n,
                Err(e) if e.kind() == io::ErrorKind::Interrupted => continue,
                Err(e) => return Err(e),
            };
            if n == 0 {
                self.eof = true;
                continue;
            }
            let mut c = self.link.conn.lock().unwrap();
            let mut slice = &buf[..n];
            while !slice.is_empty() {
                let k = c.read_tls(&mut slice)?;
                c.process_new_packets().map_err(io_err)?;
                if k == 0 {
                    break;
                }
            }
            loop {
                let mut tmp = [0u8; 32 * 1024];
                match c.reader().read(&mut tmp) {
                    Ok(0) => {
                        self.eof = true;
                        break;
                    }
                    Ok(k) => self.plain.extend_from_slice(&tmp[..k]),
                    Err(e) if e.kind() == io::ErrorKind::WouldBlock => break,
                    Err(e) if e.kind() == io::ErrorKind::UnexpectedEof => {
                        self.eof = true;
                        break;
                    }
                    Err(e) => return Err(e),
                }
            }
            flush(&mut c, &self.link.sock)?;
        }
    }
}
