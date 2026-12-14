#include <cmath>

#include "nir_test.h"

class nir_opt_undef_test : public nir_test, public ::testing::WithParamInterface<unsigned> {
protected:
   nir_opt_undef_test() : nir_test("nir_opt_undef_test") {}

   nir_alu_instr *float_add_undef()
   {
      return nir_def_as_alu(nir_fadd(b, nir_undef(b, 1, GetParam()), nir_imm_floatN_t(b, 2.0, GetParam())));
   }
};

TEST_P(nir_opt_undef_test, default_float_undef_becomes_nan)
{
   nir_alu_instr *alu = float_add_undef();
   ASSERT_TRUE(nir_opt_undef(b->shader));
   ASSERT_TRUE(nir_src_is_const(alu->src[0].src));
   EXPECT_TRUE(std::isnan(nir_src_as_float(alu->src[0].src)));
}

TEST_P(nir_opt_undef_test, disallowed_float_undef_becomes_zero)
{
   options.disallow_undef_to_nan = true;
   nir_alu_instr *alu = float_add_undef();
   ASSERT_TRUE(nir_opt_undef(b->shader));
   ASSERT_TRUE(nir_src_is_const(alu->src[0].src));
   EXPECT_EQ(nir_src_as_float(alu->src[0].src), 0.0);
   EXPECT_EQ(nir_src_as_float(alu->src[1].src), 2.0);
}

TEST_P(nir_opt_undef_test, legacy_float_undef_remains_zero)
{
   b->shader->info.use_legacy_math_rules = true;
   nir_alu_instr *alu = float_add_undef();
   ASSERT_TRUE(nir_opt_undef(b->shader));
   ASSERT_TRUE(nir_src_is_const(alu->src[0].src));
   EXPECT_EQ(nir_src_as_float(alu->src[0].src), 0.0);
}

TEST_P(nir_opt_undef_test, explicit_nan_is_preserved)
{
   options.disallow_undef_to_nan = true;
   nir_alu_instr *alu = nir_def_as_alu(nir_fadd(b, nir_imm_floatN_t(b, NAN, GetParam()), nir_imm_floatN_t(b, 2.0, GetParam())));
   EXPECT_FALSE(nir_opt_undef(b->shader));
   EXPECT_TRUE(std::isnan(nir_src_as_float(alu->src[0].src)));
}

INSTANTIATE_TEST_SUITE_P(float_bit_sizes, nir_opt_undef_test, ::testing::Values(16u, 32u, 64u));
