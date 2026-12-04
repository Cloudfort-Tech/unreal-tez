Place the built native library here, renamed to `tez_client.dll`.

Source: D:\Projects\Rust\tez
Build:  cargo build --release -p tez-client-cdylib
Copy:   target/release/tez_client_cdylib.dll -> this folder as tez_client.dll

(Or set the TEZ_CLIENT_LIBRARY environment variable to its full path during
development.)
