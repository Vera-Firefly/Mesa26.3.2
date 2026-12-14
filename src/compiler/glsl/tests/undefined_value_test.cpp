#include <array>
#include <gtest/gtest.h>

#include "ir.h"
#include "builtin_functions.h"
#include "glsl_parser_extras.h"
#include "main/mtypes.h"
#include "nir.h"
#include "nir_builder.h"
#include "pipe/p_screen.h"
#include "standalone_scaffolding.h"

class glsl_undefined_value : public ::testing::Test {
protected:
   void SetUp() override
   {
      glsl_type_singleton_init_or_ref();
      _mesa_glsl_builtin_functions_init_or_ref();
      initialize_context_to_defaults(&ctx, API_OPENGL_COMPAT);
      ctx.Version = 40;
      ctx.Const.GLSLVersion = 400;
      ctx.Const.GLSLZeroInit = 0;
      static const nir_shader_compiler_options options = [] {
         nir_shader_compiler_options result = {};
         result.disallow_undef_to_nan = true;
         result.lower_to_scalar = true;
         return result;
      }();
      ctx.screen->nir_options[MESA_SHADER_VERTEX] = &options;
      program = standalone_create_shader_program();
   }

   void TearDown() override
   {
      standalone_destroy_shader_program(program);
      free(ctx.screen);
      _mesa_glsl_builtin_functions_decref();
      glsl_type_singleton_decref();
   }

   void check_shader(const char *source,
                     std::array<float, 4> expected = {0.0, 0.0, 0.0, 0.0})
   {
      gl_shader *shader = standalone_add_shader_source(&ctx, program,
                                                      GL_VERTEX_SHADER, source);
      _mesa_glsl_compile_shader(&ctx, shader, NULL, false, false, true);
      ASSERT_EQ(shader->CompileStatus, COMPILE_SUCCESS) << shader->InfoLog;
      ASSERT_NE(shader->nir, nullptr);
      nir_shader *nir = shader->nir;
      NIR_PASS(_, nir, nir_lower_variable_initializers, nir_var_all);
      NIR_PASS(_, nir, nir_lower_returns);
      NIR_PASS(_, nir, nir_inline_functions);
      nir_remove_non_entrypoints(nir);
      NIR_PASS(_, nir, nir_opt_deref);
      NIR_PASS(_, nir, nir_split_var_copies);
      NIR_PASS(_, nir, nir_lower_var_copies);
      NIR_PASS(_, nir, nir_lower_global_vars_to_local);
      bool progress;
      do {
         progress = false;
         NIR_PASS(progress, nir, nir_lower_vars_to_ssa);
         NIR_PASS(progress, nir, nir_lower_alu_to_scalar, NULL, NULL);
         NIR_PASS(progress, nir, nir_opt_copy_prop);
         NIR_PASS(progress, nir, nir_opt_constant_folding);
         NIR_PASS(progress, nir, nir_opt_dce);
         NIR_PASS(progress, nir, nir_opt_undef);
      } while (progress);

      unsigned outputs = 0;
      nir_foreach_function_impl(impl, shader->nir) {
         nir_foreach_block(block, impl) {
            nir_foreach_instr(instr, block) {
               if (instr->type != nir_instr_type_intrinsic)
                  continue;
               nir_intrinsic_instr *intr = nir_instr_as_intrinsic(instr);
               if (intr->intrinsic != nir_intrinsic_store_deref)
                  continue;
               nir_variable *var = nir_deref_instr_get_variable(
                  nir_src_as_deref(intr->src[0]));
               if (!var || var->data.mode != nir_var_shader_out)
                  continue;
               ASSERT_TRUE(nir_src_is_const(intr->src[1]));
               ASSERT_EQ(intr->num_components, expected.size());
               for (unsigned i = 0; i < intr->num_components; i++)
                  EXPECT_EQ(nir_src_comp_as_float(intr->src[1], i), expected[i]);
               outputs++;
            }
         }
      }
      EXPECT_GT(outputs, 0u);
   }

   gl_context ctx;
   gl_shader_program *program;
};

TEST_F(glsl_undefined_value, nested_global_struct)
{
   check_shader(R"(#version 120
      struct Inner { vec3 vector; float values[2]; };
      struct Outer { Inner inner; mat2 basis; };
      Outer value;
      void main() {
         gl_Position = vec4(value.inner.vector + value.basis[0].xyx + vec3(1.0),
                            value.inner.values[1] + 1.0);
      }
   )", {1.0, 1.0, 1.0, 1.0});
}

TEST_F(glsl_undefined_value, nested_local_struct)
{
   check_shader(R"(#version 120
      struct Inner { vec3 vector; float values[2]; };
      struct Outer { Inner inner; mat2 basis; };
      void main() {
         Outer value;
         gl_Position = vec4(value.inner.vector + value.basis[1].xyx + vec3(1.0),
                            value.inner.values[0] + 1.0);
      }
   )", {1.0, 1.0, 1.0, 1.0});
}

TEST_F(glsl_undefined_value, nested_inout_preserves_written_field)
{
   check_shader(R"(#version 120
      struct Inner { vec3 vector; float values[2]; };
      struct Outer { Inner inner; mat2 basis; };
      void fill(inout Outer value) {
         value.inner.values[0] = 1.0;
         value.inner.vector.y = 2.0;
      }
      void main() {
         Outer value;
         fill(value);
         gl_Position = vec4(value.inner.vector.xy,
                            value.inner.values[0], value.inner.values[1]) + vec4(1.0);
      }
   )", {1.0, 3.0, 2.0, 1.0});
}

TEST_F(glsl_undefined_value, explicit_global_struct_initializer)
{
   check_shader(R"(#version 120
      struct Inner { vec3 vector; float intensity; };
      struct Outer { Inner inner; mat2 basis; };
      Outer value = Outer(Inner(vec3(2.0, 3.0, 4.0), 5.0), mat2(6.0));
      void main() {
         gl_Position = vec4(value.inner.vector, value.inner.intensity);
      }
   )", {2.0, 3.0, 4.0, 5.0});
}

TEST_F(glsl_undefined_value, explicit_local_struct_initializer)
{
   check_shader(R"(#version 120
      struct Inner { vec3 vector; float intensity; };
      struct Outer { Inner inner; mat2 basis; };
      void main() {
         Outer value = Outer(Inner(vec3(2.0, 3.0, 4.0), 5.0), mat2(6.0));
         gl_Position = vec4(value.inner.vector, value.inner.intensity);
      }
   )", {2.0, 3.0, 4.0, 5.0});
}

TEST_F(glsl_undefined_value, scalar_and_array)
{
   check_shader(R"(#version 120
      void main() {
         float scalar;
         vec2 values[2];
         values[0].x = 2.0;
         gl_Position = vec4(scalar, values[0], values[1].y) + vec4(1.0);
      }
   )", {1.0, 3.0, 1.0, 1.0});
}

TEST_F(glsl_undefined_value, array_of_structs)
{
   check_shader(R"(#version 120
      struct Item { vec3 vector; float scalar; };
      void main() {
         Item values[2];
         values[1].vector.z = 4.0;
         gl_Position = vec4(values[0].scalar, values[1].vector) + vec4(1.0);
      }
   )", {1.0, 1.0, 1.0, 5.0});
}

TEST_F(glsl_undefined_value, partially_written_out_struct)
{
   check_shader(R"(#version 120
      struct Item { vec3 vector; float scalar; };
      void fill(out Item value) { value.vector.y = 2.0; }
      void main() {
         Item value;
         fill(value);
         gl_Position = vec4(value.vector, value.scalar) + vec4(1.0);
      }
   )", {1.0, 3.0, 1.0, 1.0});
}
