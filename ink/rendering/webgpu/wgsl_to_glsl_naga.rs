// Copyright 2026 Google LLC
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

//! Translates a WGSL entry point into GLSL ES 3.00 using Naga.

#![forbid(unsafe_code)]

use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::ExitCode;

use naga::back::glsl;
use naga::compact::{self, KeepUnused};
use naga::front::wgsl;
use naga::proc::BoundsCheckPolicies;
use naga::valid::{Capabilities, ValidationFlags, Validator};

#[derive(Debug, PartialEq, Eq)]
struct Config {
    input_path: PathBuf,
    output_path: PathBuf,
    entry_point: String,
    es_version: u16,
    is_webgl: bool,
}

fn parse_args_from<I>(args: I) -> Result<Config, String>
where
    I: IntoIterator<Item = String>,
{
    let mut args = args.into_iter();
    let mut input_path: Option<PathBuf> = None;
    let mut output_path: Option<PathBuf> = None;
    let mut entry_point: Option<String> = None;
    let mut es_version: u16 = 300;
    let mut is_webgl = false;

    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--ep" => {
                let value = args.next().ok_or_else(|| "missing value for --ep".to_owned())?;
                entry_point = Some(value);
            }
            "-o" | "--output" => {
                let value = args.next().ok_or_else(|| format!("missing value for {arg}"))?;
                output_path = Some(PathBuf::from(value));
            }
            "--es-version" => {
                let value =
                    args.next().ok_or_else(|| "missing value for --es-version".to_owned())?;
                es_version = value
                    .parse::<u16>()
                    .map_err(|err| format!("invalid --es-version '{value}': {err}"))?;
            }
            "--webgl" => {
                is_webgl = true;
            }
            other if other.starts_with('-') => {
                return Err(format!("unknown flag: {other}"));
            }
            positional => {
                if input_path.is_some() {
                    return Err(format!("unexpected positional argument: {positional}"));
                }
                input_path = Some(PathBuf::from(positional));
            }
        }
    }

    let input_path = input_path.ok_or_else(|| "missing input WGSL path".to_owned())?;
    let output_path = output_path.ok_or_else(|| "missing -o <output> path".to_owned())?;
    let entry_point = entry_point.ok_or_else(|| "missing --ep <entry_point>".to_owned())?;

    Ok(Config { input_path, output_path, entry_point, es_version, is_webgl })
}

fn translate_wgsl(
    wgsl_source: &str,
    entry_point_name: &str,
    es_version: u16,
    is_webgl: bool,
) -> Result<String, String> {
    let mut module = wgsl::parse_str(wgsl_source)
        .map_err(|err| format!("WGSL parse error:\n{}", err.emit_to_string(wgsl_source)))?;

    // Validate the complete WGSL module before pruning entry points so compaction
    // operates on a validated IR module.
    Validator::new(ValidationFlags::all(), Capabilities::empty())
        .validate(&module)
        .map_err(|err| format!("WGSL validation error:\n{}", err.emit_to_string(wgsl_source)))?;

    module.entry_points.retain(|ep| ep.name == entry_point_name);
    let [entry_point] = module.entry_points.as_slice() else {
        return Err(format!(
            "expected exactly 1 entry point named '{entry_point_name}', found {}",
            module.entry_points.len()
        ));
    };
    let shader_stage = entry_point.stage;

    // Strip unreachable functions, globals (such as the WebGPU/Metal `vertices`
    // storage buffer), and structs so helpers only used by other entry points
    // (e.g., `unpack4xU8`, which requires GLSL ES 3.10 `bitfieldExtract`) are
    // not emitted into GLSL ES 3.00 output.
    compact::compact(&mut module, KeepUnused::No);

    let module_info = Validator::new(ValidationFlags::all(), Capabilities::empty())
        .validate(&module)
        .map_err(|err| {
            format!("WGSL validation error after compaction:\n{}", err.emit_to_string(wgsl_source))
        })?;

    let options = glsl::Options {
        version: glsl::Version::Embedded { version: es_version, is_webgl },
        writer_flags: glsl::WriterFlags::ADJUST_COORDINATE_SPACE,
        binding_map: glsl::BindingMap::default(),
        zero_initialize_workgroup_memory: false,
    };
    let pipeline_options = glsl::PipelineOptions {
        shader_stage,
        entry_point: entry_point_name.to_owned(),
        multiview: None,
    };

    let mut glsl_source = String::new();
    let mut writer = glsl::Writer::new(
        &mut glsl_source,
        &module,
        &module_info,
        &options,
        &pipeline_options,
        BoundsCheckPolicies::default(),
    )
    .map_err(|err| format!("Naga GLSL writer init error: {err}"))?;
    writer.write().map_err(|err| format!("Naga GLSL write error: {err}"))?;

    Ok(glsl_source)
}

fn translate_file(config: &Config) -> Result<(), String> {
    let wgsl_source = fs::read_to_string(&config.input_path)
        .map_err(|err| format!("failed to read {}: {err}", config.input_path.display()))?;
    let glsl_source =
        translate_wgsl(&wgsl_source, &config.entry_point, config.es_version, config.is_webgl)?;
    fs::write(&config.output_path, glsl_source)
        .map_err(|err| format!("failed to write {}: {err}", config.output_path.display()))?;
    Ok(())
}

fn main() -> ExitCode {
    let config = match parse_args_from(env::args().skip(1)) {
        Ok(config) => config,
        Err(err) => {
            eprintln!("error: {err}");
            eprintln!(
                "usage: wgsl_to_glsl_naga <input.wgsl> --ep <entry_point> -o <output.glsl> \
                 [--es-version <300|310>] [--webgl]"
            );
            return ExitCode::FAILURE;
        }
    };

    if let Err(err) = translate_file(&config) {
        eprintln!("error: {err}");
        return ExitCode::FAILURE;
    }

    ExitCode::SUCCESS
}

#[cfg(test)]
mod tests {
    use super::*;

    fn to_strings(args: &[&str]) -> Vec<String> {
        args.iter().map(|s| (*s).to_owned()).collect()
    }

    #[test]
    fn parse_args_accepts_defaults_and_options() {
        let cfg =
            parse_args_from(to_strings(&["shader.wgsl", "--ep", "vertexMainGl", "-o", "out.glsl"]))
                .expect("default args should parse");
        assert_eq!(
            cfg,
            Config {
                input_path: PathBuf::from("shader.wgsl"),
                output_path: PathBuf::from("out.glsl"),
                entry_point: "vertexMainGl".to_owned(),
                es_version: 300,
                is_webgl: false,
            }
        );

        let webgl_cfg = parse_args_from(to_strings(&[
            "shader.wgsl",
            "--ep",
            "fragmentMain",
            "--output",
            "frag.glsl",
            "--es-version",
            "310",
            "--webgl",
        ]))
        .expect("full args should parse");
        assert_eq!(webgl_cfg.es_version, 310);
        assert!(webgl_cfg.is_webgl);
    }

    #[test]
    fn parse_args_rejects_invalid_invocations() {
        assert!(parse_args_from(to_strings(&["--ep"])).is_err());
        assert!(parse_args_from(to_strings(&["-o"])).is_err());
        assert!(parse_args_from(to_strings(&["--es-version"])).is_err());
        assert!(parse_args_from(to_strings(&["--es-version", "abc"])).is_err());
        assert!(parse_args_from(to_strings(&["--unknown"])).is_err());
        assert!(parse_args_from(to_strings(&["a.wgsl", "b.wgsl"])).is_err());
        assert!(parse_args_from(to_strings(&["--ep", "main", "-o", "out.glsl"])).is_err());
        assert!(parse_args_from(to_strings(&["a.wgsl", "--ep", "main"])).is_err());
        assert!(parse_args_from(to_strings(&["a.wgsl", "-o", "out.glsl"])).is_err());
    }

    #[test]
    fn translate_wgsl_compacts_unreachable_es310_helpers_and_emits_es300() {
        let wgsl = r"
struct Uniforms {
    color: vec4<f32>,
}
@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var<storage, read> unused_ssbo: array<u32>;

fn unused_es310_helper(packed: u32) -> vec4<u32> {
    return unpack4xU8(packed);
}

@vertex
fn unused_vertex(@builtin(vertex_index) idx: u32) -> @builtin(position) vec4<f32> {
    let unpacked = unused_es310_helper(unused_ssbo[idx]);
    return vec4<f32>(vec4<f32>(unpacked));
}

@vertex
fn vertexMainGl(@location(0) pos: vec4<f32>) -> @builtin(position) vec4<f32> {
    return pos;
}

@fragment
fn fragmentMain() -> @location(0) vec4<f32> {
    return uniforms.color;
}
";
        let vert_glsl = translate_wgsl(wgsl, "vertexMainGl", 300, false)
            .expect("vertex shader should translate");
        assert!(vert_glsl.starts_with("#version 300 es\n"));
        assert!(!vert_glsl.contains("bitfieldExtract"));
        assert!(!vert_glsl.contains("std430"));

        let frag_glsl = translate_wgsl(wgsl, "fragmentMain", 300, true)
            .expect("fragment shader should translate");
        assert!(frag_glsl.starts_with("#version 300 es\n"));
        assert!(frag_glsl.contains("Uniforms_block_0Fragment"));
        assert!(!frag_glsl.contains("bitfieldExtract"));
    }

    #[test]
    fn translate_wgsl_reports_parse_validation_and_missing_entry_point_errors() {
        assert!(translate_wgsl("not valid wgsl", "main", 300, false).is_err());
        let valid_wgsl =
            "@fragment fn fragmentMain() -> @location(0) vec4<f32> { return vec4<f32>(1.0); }";
        let err = translate_wgsl(valid_wgsl, "missingEntry", 300, false)
            .expect_err("missing entry point should fail");
        assert!(err.contains("missingEntry"));
    }

    #[test]
    fn translate_file_reads_writes_and_reports_io_errors() {
        let tmp_dir = env::var_os("TEST_TMPDIR").map(PathBuf::from).unwrap_or_else(env::temp_dir);
        let input_path = tmp_dir.join("wgsl_to_glsl_naga_test_input.wgsl");
        let output_path = tmp_dir.join("wgsl_to_glsl_naga_test_output.glsl");
        fs::write(
            &input_path,
            "@fragment fn fragmentMain() -> @location(0) vec4<f32> { return vec4<f32>(1.0); }",
        )
        .expect("should write temp WGSL");

        let cfg = Config {
            input_path: input_path.clone(),
            output_path: output_path.clone(),
            entry_point: "fragmentMain".to_owned(),
            es_version: 300,
            is_webgl: false,
        };
        translate_file(&cfg).expect("translate_file should succeed");
        let glsl = fs::read_to_string(&output_path).expect("should read generated GLSL");
        assert!(glsl.starts_with("#version 300 es\n"));

        let missing_cfg = Config {
            input_path: tmp_dir.join("does_not_exist.wgsl"),
            output_path,
            entry_point: "fragmentMain".to_owned(),
            es_version: 300,
            is_webgl: false,
        };
        assert!(translate_file(&missing_cfg).is_err());
    }
}
