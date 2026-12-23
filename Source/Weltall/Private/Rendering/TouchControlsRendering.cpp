#include "Rendering/TouchControlsRendering.h"

#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "ShaderParameterStruct.h"

namespace
{
	class FTouchControlsPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FTouchControlsPS);
		SHADER_USE_PARAMETER_STRUCT(FTouchControlsPS, FGlobalShader);

		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER(FVector2f, Centre)
			SHADER_PARAMETER(float, Radius)
			SHADER_PARAMETER(uint32, Kind)
			SHADER_PARAMETER(uint32, Held)
			SHADER_PARAMETER(FVector2f, Knob)
			SHADER_PARAMETER(float, KnobRadius)
			SHADER_PARAMETER(float, Opacity)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()
	};
}

IMPLEMENT_GLOBAL_SHADER(FTouchControlsPS, "/Weltall/Private/TouchControls.usf", "MainPS", SF_Pixel);

void AddTouchControlsPasses(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, const Weltall::FTouchControlsDraw& Controls)
{
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	const TShaderMapRef<FTouchControlsPS> PixelShader(ShaderMap);
	const FIntRect Target(FIntPoint::ZeroValue, Output->Desc.Extent);
	for (const Weltall::FTouchControlsDraw::FControl& Control : Controls.Controls)
	{
		const Weltall::FDisplayRect Square = Weltall::TouchControlArea(Control);
		FIntRect Area(Square.X, Square.Y, Square.X + Square.Width, Square.Y + Square.Height);
		Area.Clip(Target);
		if (Area.Area() <= 0)
		{
			continue;
		}
		FTouchControlsPS::FParameters* Parameters = GraphBuilder.AllocParameters<FTouchControlsPS::FParameters>();
		Parameters->Centre = FVector2f(Control.X, Control.Y);
		Parameters->Radius = Control.Radius;
		Parameters->Kind = Control.Kind;
		Parameters->Held = Control.Held;
		Parameters->Knob = FVector2f(Control.KnobX, Control.KnobY);
		Parameters->KnobRadius = Weltall::FTouchControlsDraw::KnobRadius;
		Parameters->Opacity = Controls.Opacity;
		Parameters->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);
		FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("TouchControl"), PixelShader, Parameters, Area,
			TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI());
	}
}
