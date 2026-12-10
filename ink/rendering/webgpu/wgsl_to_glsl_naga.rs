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

//! Build-time tool for `generate_shader` that translates a single WGSL entry
//! point into GLSL ES 3.00 using Naga.

#![forbid(unsafe_code)]

use std::env;
use std::fs;
use std::process::ExitCode;

use naga::back::glsl;
use naga::compact::{self, KeepUnused};
use naga::front::wgsl;
use naga::proc::BoundsCheckPolicies;
use naga::valid::{Capabilities, ValidationFlags, Validator};

fn translate_wgsl(wgsl_source: &str, entry_point_name: &str) -> Result<String, String> {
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
        version: glsl::Version::Embedded { version: 300, is_webgl: false },
        writer_flags: glsl::WriterFlags::empty(),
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

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let [input_path, entry_point, output_path] = args.as_slice() else {
        eprintln!("usage: wgsl_to_glsl_naga <input.wgsl> <entry_point> <output.glsl>");
        return ExitCode::FAILURE;
    };

    let wgsl_source = match fs::read_to_string(input_path) {
        Ok(source) => source,
        Err(err) => {
            eprintln!("error: failed to read {input_path}: {err}");
            return ExitCode::FAILURE;
        }
    };

    let glsl_source = match translate_wgsl(&wgsl_source, entry_point) {
        Ok(source) => source,
        Err(err) => {
            eprintln!("error: {err}");
            return ExitCode::FAILURE;
        }
    };

    if let Err(err) = fs::write(output_path, glsl_source) {
        eprintln!("error: failed to write {output_path}: {err}");
        return ExitCode::FAILURE;
    }

    ExitCode::SUCCESS
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn translate_wgsl_strips_unreachable_declarations_and_es310_helpers() {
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
        let vert_glsl =
            translate_wgsl(wgsl, "vertexMainGl").expect("vertex shader should translate");
        assert!(vert_glsl.starts_with("#version 300 es\n"));
        assert!(!vert_glsl.contains("unused_es310_helper"));
        assert!(!vert_glsl.contains("bitfieldExtract"));
        assert!(!vert_glsl.contains("std430"));
        assert!(!vert_glsl.contains("Uniforms"));
        assert!(!vert_glsl.contains("gl_Position.yz"));

        let frag_glsl =
            translate_wgsl(wgsl, "fragmentMain").expect("fragment shader should translate");
        assert!(frag_glsl.starts_with("#version 300 es\n"));
        assert!(frag_glsl.contains("Uniforms_block_0Fragment"));
        assert!(!frag_glsl.contains("unused_es310_helper"));
        assert!(!frag_glsl.contains("bitfieldExtract"));
        assert!(!frag_glsl.contains("std430"));
    }
}
