fn main() {
    println!("cargo:rerun-if-changed=win32");
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        cc::Build::new()
            .files([
                "win32/editor.c",
                "win32/pages.c",
                "win32/recent.c",
                "win32/objects.c",
            ])
            .define("UNICODE", None)
            .define("_UNICODE", None)
            .define("_WIN32_WINNT", "0x0603")
            .compile("hop_ui");
        let output =
            std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("hop-res.o");
        let result = std::process::Command::new("armv7-w64-mingw32-windres")
            .current_dir("win32")
            .args(["-c", "65001", "hop.rc", "-O", "coff", "-o"])
            .arg(&output)
            .status()
            .expect("ARM windres");
        assert!(result.success(), "Windows resource compilation failed");
        println!("cargo:rustc-link-arg={}", output.display());
        for lib in [
            "comdlg32", "gdi32", "shell32", "user32", "winspool", "advapi32",
        ] {
            println!("cargo:rustc-link-lib={lib}");
        }
    }
}
