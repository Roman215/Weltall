#include "Rendering/FrameRenderer.h"

#include "Kit/Gpu/RenderPass.h"
#include "Rendering/CrtRenderer.h"
#include "Rendering/DrawListRenderer.h"
#include "Rendering/MovieRenderer.h"
#include "Rendering/MovieTextures.h"
#include "Rendering/PicturePasses.h"
#include "Rendering/PictureRenderer.h"
#include "Rendering/SceneRenderer.h"
#include "Rendering/TouchControlsRenderer.h"
#include "Rendering/VramRenderer.h"
#include "Rendering/VramTexture.h"
#include "Scene/BattleScreenWaveDraw.h"
#include "Scene/FieldPictureDraw.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace Weltall::Sdl
{
	namespace
	{
		/** The screen a picture is written into VRAM from. */
		constexpr FFramePlace ScreenPlace{PlayScreen.Width, PlayScreen.Height, {{0, 0, PlayScreen.Width, PlayScreen.Height}, 0}, false};

		/** The own picture, of its size, of a part of a place: it lies at the picture's corner. */
		FFramePlace OwnPlace(const FFramePlace& Place, const FPictureArea& Area)
		{
			return {Area.Rect.Width, Area.Rect.Height, {{0, 0, Area.Rect.Width, Area.Rect.Height}, Area.WholeScale}, Place.bTouchOverlay};
		}

		SDL_GPUTexture* DrawnPicture(const std::shared_ptr<IDisplayPicture>& Picture, EPictureUse Use, const FFramePlace& Place)
		{
			return Picture != nullptr ? static_cast<const FPictureTextures&>(*Picture).Drawn(Use, Place) : nullptr;
		}

		/** A layer made ready: the passes it needs before the frame's own, if any, and its part in that. */
		struct FReadyLayer
		{
			std::function<void(SDL_GPUCommandBuffer*)> Before;
			std::function<void(const SdlKit::FRenderPass&)> Draw;
		};
	}

	struct FFrameRenderer::FReadying
	{
		SDL_GPUCopyPass* Copy;
		const FFramePlace& Place;
		FScreenSize Screen;
		std::vector<FReadyLayer> Layers;
	};

	std::unique_ptr<FFrameRenderer> FFrameRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat)
	{
		std::unique_ptr<FFrameRenderer> Renderer(new FFrameRenderer());
		Renderer->Device = Device;
		Renderer->Format = TargetFormat;
		if (!FVramTexture::IsSupported(Device) || !Renderer->Common.Create(Device))
		{
			return nullptr;
		}
		Renderer->DrawLists = FDrawListRenderer::Create(Device, TargetFormat, Renderer->Common);
		Renderer->Movies = FMovieRenderer::Create(Device, TargetFormat, Renderer->Common);
		Renderer->Pictures = FPictureRenderer::Create(Device, TargetFormat, FSceneRenderer::MultisampledCount(Device, TargetFormat), Renderer->Common);
		Renderer->Passes = FPicturePasses::Create(Device, TargetFormat, Renderer->Common);
		Renderer->Vrams = FVramRenderer::Create(Device, Renderer->Common);
		Renderer->Crt = FCrtRenderer::Create(Device, TargetFormat, Renderer->Common);
		Renderer->TouchControls = FTouchControlsRenderer::Create(Device, TargetFormat);
		if (!Renderer->DrawLists || !Renderer->Movies || !Renderer->Pictures || !Renderer->Passes || !Renderer->Vrams || !Renderer->Crt
			|| !Renderer->TouchControls)
		{
			return nullptr;
		}
		Renderer->Scenes = FSceneRenderer::Create(Device, TargetFormat, Renderer->Common, *Renderer->Pictures, *Renderer->Passes);
		return Renderer->Scenes ? std::move(Renderer) : nullptr;
	}

	FFrameRenderer::~FFrameRenderer() = default;

	void FFrameRenderer::Render(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int32 Width, int32 Height, const FDisplayOptions& Options,
		const FDisplayFrame& Frame, const FTouchControlsDraw& Touch)
	{
		Show(Commands, Target, Width, Height, Options, Frame, Touch.IsShown());
		if (Touch.IsShown())
		{
			TouchControls->Draw(SdlKit::FRenderPass::Over(Commands, Target, Width, Height), Touch);
		}
	}

	void FFrameRenderer::Show(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int32 Width, int32 Height, const FDisplayOptions& Options,
		const FDisplayFrame& Frame, bool bTouchOverlay)
	{
		const FPictureArea Shown = PictureArea(Width, Height, Options, Frame.Screen);
		const FPictureArea Whole = ComposedArea(Shown, Options, Frame.Screen);
		const bool bCrt = Options.Crt != ECrtFilter::Off;
		if ((!bCrt && Whole.Rect.Height == Shown.Rect.Height) || Shown.Rect.Width <= 0 || Shown.Rect.Height <= 0)
		{
			Draw(Commands, Target, {Width, Height, Shown, bTouchOverlay}, Frame);
			return;
		}
		SDL_GPUTexture* Picture = Composed.Fit(Device, Format, Whole.Rect.Width, Whole.Rect.Height);
		if (Picture != nullptr)
		{
			Draw(Commands, Picture, {Whole.Rect.Width, Whole.Rect.Height, Whole, bTouchOverlay}, Frame);
		}
		const bool bLit = bCrt && Picture != nullptr && Crt->Light(Commands, Picture, Whole, Shown.Rect, CrtParameters(ShownCrtLook(Options)), Frame.Screen);
		const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::OnBlack(Commands, Target, Width, Height);
		if (bLit)
		{
			Crt->Draw(Pass);
		}
		else if (!bCrt)
		{
			Passes->Stretch(Pass, Picture, Shown.Rect);
		}
	}

	void FFrameRenderer::Draw(SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, const FFramePlace& Place, const FDisplayFrame& Frame)
	{
		// Before this frame's own layers are made ready: the pictures among them are frames too, drawn with the same renderers.
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			DrawSources(Commands, Place, Layer);
		}
		DrawLists->BeginFrame();
		Pictures->BeginFrame();
		Scenes->BeginFrame();
		FReadying Readying{SDL_BeginGPUCopyPass(Commands), Place, Frame.Screen, {}};
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			std::visit([this, &Readying](const auto& Shown) { Ready(Readying, Shown); }, Layer);
		}
		DrawLists->Upload(Readying.Copy);
		Pictures->Upload(Readying.Copy);
		SDL_EndGPUCopyPass(Readying.Copy);
		for (const FReadyLayer& Layer : Readying.Layers)
		{
			if (Layer.Before)
			{
				Layer.Before(Commands);
			}
		}
		const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::OnBlack(Commands, Target, Place.Width, Place.Height);
		for (const FReadyLayer& Layer : Readying.Layers)
		{
			Layer.Draw(Pass);
		}
	}

	void FFrameRenderer::DrawSources(SDL_GPUCommandBuffer* Commands, const FFramePlace& Place, const FDisplayLayer& Layer)
	{
		if (const auto* Part = std::get_if<FDisplayListPart>(&Layer))
		{
			Follow(Commands, Part->List->Vram);
			Follow(Commands, Part->List->IconVram);
		}
		else if (const auto* Scene = std::get_if<FDisplayScene>(&Layer))
		{
			Follow(Commands, Scene->Vram);
		}
		else if (const auto* Trails = std::get_if<FDisplayTrails>(&Layer))
		{
			Follow(Commands, Trails->Scene.Vram);
		}
		else if (const auto* Picture = std::get_if<FDisplayPicture>(&Layer))
		{
			DrawPicture(Commands, Picture->Picture, Picture->bStill ? EPictureUse::Target : EPictureUse::Area, Picture->bStill ? Place : OwnPlace(Place, Place.Area));
		}
		else if (const auto* Blurred = std::get_if<FDisplayBlurredPicture>(&Layer))
		{
			DrawPicture(Commands, Blurred->Picture, EPictureUse::Target, Place);
		}
		else if (const auto* Transition = std::get_if<FDisplayTransition>(&Layer))
		{
			DrawPicture(Commands, Transition->Picture, EPictureUse::Area, OwnPlace(Place, Place.Area.Rows(Transition->Screen)));
		}
		else if (const auto* Wave = std::get_if<FDisplayScreenWave>(&Layer))
		{
			DrawPicture(Commands, Wave->Picture, EPictureUse::Area, OwnPlace(Place, Place.Area.Rows(Wave->Screen)));
		}
	}

	void FFrameRenderer::Follow(SDL_GPUCommandBuffer* Commands, const std::shared_ptr<IDisplayVram>& Vram)
	{
		if (Vram == nullptr)
		{
			return;
		}
		FVramTexture& Texture = static_cast<FVramTexture&>(*Vram);
		if (Texture.HasUpload())
		{
			SDL_GPUCopyPass* Copy = SDL_BeginGPUCopyPass(Commands);
			Texture.Upload(Copy);
			SDL_EndGPUCopyPass(Copy);
		}
		// Taken first: a picture whose frame draws from this VRAM itself finds nothing left to write.
		for (const FDisplayScreenWrite& Write : Texture.TakeScreenWrites())
		{
			Vrams->WriteScreen(Commands, Texture, Write.Region, DrawPicture(Commands, Write.Picture, EPictureUse::Screen, ScreenPlace));
		}
		Vrams->Upscale(Commands, Texture);
	}

	SDL_GPUTexture* FFrameRenderer::DrawPicture(SDL_GPUCommandBuffer* Commands, const std::shared_ptr<IDisplayPicture>& Picture, EPictureUse Use,
		const FFramePlace& Place)
	{
		if (Picture == nullptr)
		{
			return nullptr;
		}
		FPictureTextures& Textures = static_cast<FPictureTextures&>(*Picture);
		if (Place.Width <= 0 || Place.Height <= 0)
		{
			return nullptr;
		}
		SDL_GPUTexture* Texture = Textures.Drawn(Use, Place);
		if (Texture == nullptr)
		{
			Texture = Textures.Make(Use, Place, Device, Format);
			if (Texture != nullptr)
			{
				Draw(Commands, Texture, Place, Textures.Shown());
			}
		}
		return Texture;
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayListPart& Part)
	{
		const FDisplayList& List = *Part.List;
		const FDrawListTarget Target{Frame.Place.Width, Frame.Place.Height, DisplayListRect(List, Frame.Place.Area, Frame.Screen), List.Screen};
		FDrawListFrame Drawn = DisplayListFrame(Part, Frame.Place.Area, Frame.Place.bTouchOverlay);
		const std::size_t End = Drawn.End;
		for (FDisplayListStretch Stretch = NextDisplayListStretch(List, Drawn.First, End); Stretch.First < Stretch.End;
			 Stretch = NextDisplayListStretch(List, Stretch.End, End))
		{
			Drawn.First = Stretch.First;
			Drawn.End = Stretch.End;
			Frame.Layers.push_back({nullptr, [this, Prepared = DrawLists->Prepare(Drawn, Target, static_cast<const FVramTexture&>(*Stretch.Vram))](const SdlKit::FRenderPass& Pass)
			{
				DrawLists->Draw(Pass, Prepared);
			}});
		}
	}

	void FFrameRenderer::Ready(FReadying& Frame, const std::shared_ptr<const FDisplayMovie>& Movie)
	{
		if (Movie->Picture == nullptr)
		{
			return;
		}
		FMoviePictureTexture& Picture = static_cast<FMoviePictureTexture&>(*Movie->Picture);
		Picture.Upload(Device, Frame.Copy);
		const FMovieRenderer::FPlacement Placement{Frame.Place.Area.ScreenRect(Movie->Screen), Movie->Screen, Movie->Window};
		Frame.Layers.push_back({[this, &Picture](SDL_GPUCommandBuffer* Commands) { Movies->Upscale(Commands, Picture); },
			[this, &Picture, Placement](const SdlKit::FRenderPass& Pass) { Movies->Draw(Pass, Picture, Placement); }});
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayScene& Scene)
	{
		const FSceneRenderer::FReadyScene& Prepared = Scenes->Prepare(Frame.Copy, Scene, Frame.Place.Area.Rows(Scene.Screen).Rect);
		Frame.Layers.push_back({[this, &Prepared](SDL_GPUCommandBuffer* Commands) { Scenes->DrawPicture(Commands, Prepared); },
			[this, &Prepared](const SdlKit::FRenderPass& Pass) { Scenes->Draw(Pass, Prepared); }});
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayPicture& Picture)
	{
		if (Picture.bStill)
		{
			Frame.Layers.push_back({nullptr, [this, Texture = DrawnPicture(Picture.Picture, EPictureUse::Target, Frame.Place)](const SdlKit::FRenderPass& Pass)
			{
				Passes->Copy(Pass, Texture, {0, 0, Pass.Width(), Pass.Height()}, 0, 0);
			}});
			return;
		}
		FFieldPictureDraw Over = PictureOver(Frame.Place.Area.Rect, Picture.Scale);
		Over.ColorScale = Picture.Brightness;
		Over.Blend = Picture.Blend;
		const FPictureRenderer::FPrepared Prepared = Pictures->Prepare(DrawnPicture(Picture.Picture, EPictureUse::Area, OwnPlace(Frame.Place, Frame.Place.Area)), Over);
		Frame.Layers.push_back({nullptr, [this, Prepared](const SdlKit::FRenderPass& Pass) { Pictures->Draw(Pass, Prepared); }});
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayBlurredPicture& Blurred)
	{
		SDL_GPUTexture* Whole = DrawnPicture(Blurred.Picture, EPictureUse::Target, Frame.Place);
		const FDisplayRect Rows = Frame.Place.Area.Rows(Blurred.Screen).Rect;
		if (Whole == nullptr || Blurred.Blurs <= 0)
		{
			return;
		}
		if (Blurred.Blurs > 1)
		{
			Blurring.Fit(Frame.Place, Device, Format);
		}
		const float Step = static_cast<float>(Rows.Height) / static_cast<float>(Blurred.Screen.Height);
		// Each blur of the one before, the last into the frame.
		const auto Source = [this, Whole](int32 Blur) { return Blur == 1 ? Whole : Blurring.Texture(Blur - 1); };
		Frame.Layers.push_back({[this, Source, Rows, Step, Blurs = Blurred.Blurs, Width = Frame.Place.Width, Height = Frame.Place.Height](SDL_GPUCommandBuffer* Commands)
		{
			for (int32 Blur = 1; Blur < Blurs && Blurring.Texture(Blur) != nullptr; ++Blur)
			{
				Passes->Blur(SdlKit::FRenderPass::Over(Commands, Blurring.Texture(Blur), Width, Height), Source(Blur), Rows, Step);
			}
		}, [this, Source, Rows, Step, Blurs = Blurred.Blurs](const SdlKit::FRenderPass& Pass) { Passes->Blur(Pass, Source(Blurs), Rows, Step); }});
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayTransition& Transition)
	{
		const FPictureArea Rows = Frame.Place.Area.Rows(Transition.Screen);
		const FPictureRenderer::FPrepared Prepared = Pictures->Prepare(DrawnPicture(Transition.Picture, EPictureUse::Area, OwnPlace(Frame.Place, Rows)),
			BattleTransitionTriangles(*Transition.Draw, Rows.Rect));
		Frame.Layers.push_back({nullptr, [this, Prepared, Rows = Rows.Rect, Background = Transition.Draw->Background](const SdlKit::FRenderPass& Pass)
		{
			Passes->Fill(Pass, Rows, Background);
			Pictures->Draw(Pass, Prepared);
		}});
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayScreenWave& Wave)
	{
		const FPictureArea Area = Frame.Place.Area.Rows(Wave.Screen);
		const FDisplayRect Rows = Area.Rect;
		if (Wave.Draw.bBlack || Rows.Width <= 0 || Rows.Height <= 0)
		{
			Frame.Layers.push_back({nullptr, [this, Rows](const SdlKit::FRenderPass& Pass) { Passes->Fill(Pass, Rows, {}); }});
			return;
		}
		SDL_GPUTexture* Before = DrawnPicture(Wave.Picture, EPictureUse::Area, OwnPlace(Frame.Place, Area));
		FPictureBuffers& Buffers = static_cast<FPictureBuffers&>(*Wave.Buffers);
		const bool bFresh = Buffers.Fit(Frame.Place, Device, Format);
		if (Buffers.Texture(0) == nullptr || Buffers.Texture(1) == nullptr)
		{
			return;
		}
		if (Buffers.WaveFrames == nullptr)
		{
			Buffers.WaveFrames = std::make_unique<FBattleScreenWaveFrames>();
		}
		if (bFresh)
		{
			// The frames drawn so far are drawn again from the first.
			Buffers.WaveDrawn = 0;
			Buffers.WaveFrames->Restart();
		}
		Buffers.WaveFurthest = std::max(Buffers.WaveFurthest, Wave.Draw.Position);
		const int32 Shown = static_cast<int32>(std::ceil(Buffers.WaveFurthest));
		// Each frame before the shown one once, into its own buffer over what that held two frames before.
		std::vector<std::pair<SDL_GPUTexture*, FPictureRenderer::FPrepared>> Earlier;
		while (Buffers.WaveDrawn < Shown - 1)
		{
			++Buffers.WaveDrawn;
			Earlier.emplace_back(Buffers.Texture(Buffers.WaveDrawn),
				Pictures->Prepare(Before, BattleTransitionTriangles(Buffers.WaveFrames->Take(Buffers.WaveDrawn, 1.0f), Rows)));
		}
		const FPictureRenderer::FPrepared Last = Pictures->Prepare(Before,
			BattleTransitionTriangles(Buffers.WaveFrames->Take(Shown, Buffers.WaveFurthest - static_cast<float>(Shown - 1)), Rows));
		Frame.Layers.push_back({[this, bFresh, Before, Rows, &Buffers, Earlier = std::move(Earlier), Width = Frame.Place.Width, Height = Frame.Place.Height](
									SDL_GPUCommandBuffer* Commands)
		{
			for (int32 Index = 0; bFresh && Index < 2; ++Index)
			{
				Passes->Copy(SdlKit::FRenderPass::OnBlack(Commands, Buffers.Texture(Index), Width, Height), Before, Rows, Rows.X, Rows.Y);
			}
			for (const auto& [Buffer, Triangles] : Earlier)
			{
				Pictures->Draw(SdlKit::FRenderPass::Over(Commands, Buffer, Width, Height), Triangles);
			}
		}, [this, Last, Rows, Under = Buffers.Texture(Shown - 2)](const SdlKit::FRenderPass& Pass)
		{
			// The shown frame's buffer holds the frame two before it, both buffers the picture before the first two.
			Passes->Copy(Pass, Under, Rows, 0, 0);
			Pictures->Draw(Pass, Last);
		}});
	}

	void FFrameRenderer::Ready(FReadying& Frame, const FDisplayTrails& Trails)
	{
		const FDisplayRect Rows = Frame.Place.Area.Rows(Trails.Scene.Screen).Rect;
		FPictureBuffers& Buffers = static_cast<FPictureBuffers&>(*Trails.Buffers);
		const bool bFresh = Buffers.Fit(Frame.Place, Device, Format);
		if (Buffers.Texture(0) == nullptr || Buffers.Texture(1) == nullptr)
		{
			return;
		}
		std::function<void(SDL_GPUCommandBuffer*)> Before;
		if (bFresh || Buffers.PassDrawn != Trails.Pass)
		{
			// Drawn in the painter's order straight over the frame before, as the console draws; the display shows the latest.
			const FSceneRenderer::FReadyScene& Scene = Scenes->Prepare(Frame.Copy, Trails.Scene, Rows);
			Before = [this, bFresh, &Scene, Rows, From = Buffers.Texture(Buffers.Shown), Into = Buffers.Texture(1 - Buffers.Shown), Width = Frame.Place.Width,
						 Height = Frame.Place.Height](SDL_GPUCommandBuffer* Commands)
			{
				for (SDL_GPUTexture* Texture : {From, Into})
				{
					if (bFresh)
					{
						SdlKit::FRenderPass::OnBlack(Commands, Texture, Width, Height);
					}
				}
				const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::Over(Commands, Into, Width, Height);
				Passes->Dim(Pass, From, Rows);
				Scenes->Draw(Pass, Scene);
			};
			Buffers.Shown = 1 - Buffers.Shown;
			Buffers.PassDrawn = Trails.Pass;
		}
		Frame.Layers.push_back({std::move(Before), [this, Rows, Latest = Buffers.Texture(Buffers.Shown)](const SdlKit::FRenderPass& Pass)
		{
			Passes->Copy(Pass, Latest, Rows, 0, 0);
		}});
	}
}
