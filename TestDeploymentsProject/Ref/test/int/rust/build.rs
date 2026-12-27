//! Generates the Rust API from the Ref deployment's dictionary.
//!
//! The dictionary is the deployment's own build output rather than a checked-in copy, so
//! the sequences always match the flight software under test. `REF_DICTIONARY` names it
//! (the integration test sets it to the dictionary the GDS is running with); otherwise
//! the first `build-artifacts/<platform>/Ref/dict/RefTopologyDictionary.json` is used.

use std::path::{Path, PathBuf};

const DICTIONARY_ENV: &str = "REF_DICTIONARY";
const DICTIONARY_NAME: &str = "RefTopologyDictionary.json";

fn dictionary() -> PathBuf {
    if let Some(path) = std::env::var_os(DICTIONARY_ENV) {
        return PathBuf::from(path);
    }

    // TestDeploymentsProject/Ref/test/int/rust -> TestDeploymentsProject/build-artifacts
    let artifacts = Path::new("../../../../build-artifacts");
    let found = std::fs::read_dir(artifacts).ok().and_then(|platforms| {
        platforms
            .filter_map(Result::ok)
            .map(|platform| platform.path().join("Ref/dict").join(DICTIONARY_NAME))
            .find(|path| path.is_file())
    });
    found.unwrap_or_else(|| {
        panic!(
            "no {DICTIONARY_NAME} under {}. Build the Ref deployment first, or set \
             {DICTIONARY_ENV} to its dictionary",
            artifacts.display()
        )
    })
}

pub fn main() {
    println!("cargo::rerun-if-env-changed={DICTIONARY_ENV}");
    let path = dictionary();
    fprime_build::generate(path.to_str().expect("dictionary path is not UTF-8"));
}
