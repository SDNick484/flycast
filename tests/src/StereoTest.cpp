#include "types.h"
#include "rend/transform_matrix.h"

#include "gtest/gtest.h"

class StereoTest : public ::testing::Test
{
protected:
	static constexpr int EyeWidth = 1280;
	static constexpr int Height = 960;
	static constexpr float Separation = 0.02f;
	static constexpr float Convergence = 50.f;

	void SetUp() override
	{
		widescreen = config::Widescreen;
		config::Widescreen = false;
		ctx.isRTT = false;
		ctx.globClip = { 640, 480 };
		ctx.tileClip = { { 0, 0 }, { 640, 480 } };
		ctx.fbClip = ctx.tileClip;
		ctx.scaler_ctl.full = 0;
		ctx.scaler_ctl.vscalefactor = 1024;
		ctx.framebufferWidth = EyeWidth;
		ctx.framebufferHeight = Height;
	}

	void TearDown() override {
		config::Widescreen = widescreen;
	}

	void calcMatrices()
	{
		mono.CalcMatrices(&ctx, EyeWidth, Height);
		right.CalcMatrices(&ctx, EyeWidth, Height);
		right.setStereoEye(EyeWidth, Separation, Convergence);
	}

	glm::vec4 shift(float invW) const
	{
		const glm::vec4 pos(200.f, 100.f, invW, 1.f);
		return right.GetNormalMatrix() * pos - mono.GetNormalMatrix() * pos;
	}

	void expectScissorMoved()
	{
		const Rect expected = mono.getBaseScissor();
		const Rect actual = right.getBaseScissor();
		EXPECT_EQ(expected.origin.x + EyeWidth, actual.origin.x);
		EXPECT_EQ(expected.origin.y, actual.origin.y);
		EXPECT_EQ(expected.size.x, actual.size.x);
		EXPECT_EQ(expected.size.y, actual.size.y);
	}

	rend_context ctx{};
	TransformMatrix mono;
	TransformMatrix right;
	bool widescreen = false;
};

TEST_F(StereoTest, shiftDependsOnDepth)
{
	calcMatrices();
	EXPECT_NEAR(Separation, shift(0.f).x, 1e-5f);					// infinity
	EXPECT_NEAR(0.f, shift(1.f / Convergence).x, 1e-5f);			// screen depth
	EXPECT_NEAR(-Separation, shift(2.f / Convergence).x, 1e-5f);	// half way to the viewer
}

TEST_F(StereoTest, onlyXIsShifted)
{
	calcMatrices();
	const glm::vec4 delta = shift(0.5f);
	EXPECT_EQ(0.f, delta.y);
	EXPECT_EQ(0.f, delta.z);
	EXPECT_EQ(0.f, delta.w);
}

TEST_F(StereoTest, baseScissor)
{
	calcMatrices();
	expectScissorMoved();
}

TEST_F(StereoTest, baseScissorWidescreen)
{
	config::Widescreen = true;
	calcMatrices();
	expectScissorMoved();
}

TEST_F(StereoTest, tileClip)
{
	calcMatrices();
	// Inside clipping, columns 1 to 2, rows 0 to 1
	const u32 tileclip = (3u << 28) | (1 << 17) | (2 << 6) | 1;
	Rect expected;
	Rect actual;
	ASSERT_EQ(TileClipping::Inside, mono.getTileClip(tileclip, expected));
	ASSERT_EQ(TileClipping::Inside, right.getTileClip(tileclip, actual));
	EXPECT_EQ(expected.origin.x + EyeWidth, actual.origin.x);
	EXPECT_EQ(expected.origin.y, actual.origin.y);
	EXPECT_EQ(expected.size.x, actual.size.x);
	EXPECT_EQ(expected.size.y, actual.size.y);
}

TEST_F(StereoTest, calcMatricesResetsTheEye)
{
	config::Widescreen = true;
	calcMatrices();
	right.CalcMatrices(&ctx, EyeWidth, Height);
	EXPECT_EQ(mono.GetNormalMatrix(), right.GetNormalMatrix());
	EXPECT_EQ(mono.GetViewportMatrix(), right.GetViewportMatrix());
	EXPECT_EQ(0, right.getBaseScissor().origin.x);
}
