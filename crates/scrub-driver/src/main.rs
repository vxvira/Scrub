fn main() {
    // the sidecar and the CLI share one entry point; `serve` keeps stdout for the protocol
    let code = scrub_driver::cli::main_with_args();
    std::process::exit(code);
}
