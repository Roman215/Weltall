#pragma once

#include "CoreMinimal.h"
#include "Display/DisplayDevice.h"
#include "Rendering/FieldSceneRendering.h"

class FMoviePictureTexture;
class FMovieSubtitleTexture;
class FVramTexture;

/** A VRAM of the game's display as the passes draw from it. */
class FDisplayVram final : public Weltall::IDisplayVram
{
public:
	FDisplayVram();

	virtual void SetUpscaled(bool bUpscaled) override;
	virtual bool Follow(const Weltall::FVram& Vram) override;
	virtual void WriteScreen(std::span<const Weltall::FDisplayScreenWrite> Written) override;
	virtual void FollowPictures(const Weltall::FVram& Vram, const Weltall::FDisplayTextureUses& Uses) override;
	virtual const Weltall::IReplacedTexels& Replaced() const override;

	const TSharedRef<FVramTexture> Texture;
};

/** A movie's subtitle line as the movie's shaders lay it over the picture. */
class FDisplayMovieLine final : public Weltall::IDisplayMovieLine
{
public:
	explicit FDisplayMovieLine(TSharedRef<FMovieSubtitleTexture> InTexture) : Texture(MoveTemp(InTexture)) {}

	const TSharedRef<FMovieSubtitleTexture> Texture;
};

/** A movie's picture as the movie's shaders bring it to the display. */
class FDisplayMoviePicture final : public Weltall::IDisplayMoviePicture
{
public:
	explicit FDisplayMoviePicture(TSharedRef<FMoviePictureTexture> InTexture) : Texture(MoveTemp(InTexture)) {}

	const TSharedRef<FMoviePictureTexture> Texture;
};

/** A 3D scene's mesh with its buffers. */
class FDisplaySceneMesh final : public Weltall::IDisplaySceneMesh
{
public:
	explicit FDisplaySceneMesh(Weltall::FFieldSceneMesh&& InMesh) : Kept(MoveTemp(InMesh)) {}

	virtual const Weltall::FFieldSceneMesh& Mesh() const override { return Kept; }

	const FFieldSceneMesh Kept;
};

/** What the game's display keeps on the GPU, as render resources. Game thread. */
class WELTALL_API FGameDisplayDevice final : public Weltall::IDisplayDevice
{
public:
	virtual std::shared_ptr<Weltall::IDisplayVram> MakeVram() override;
	virtual std::shared_ptr<Weltall::IDisplayMovieLine> MakeMovieLine(const Weltall::FMovieSubtitlePicture& Line, int32 Width, int32 Height) override;
	virtual std::shared_ptr<Weltall::IDisplayMoviePicture> MakeMoviePicture(const std::shared_ptr<const Weltall::FMdecPicture>& Picture,
		Weltall::EMovieFilter Filter, std::shared_ptr<Weltall::IDisplayMovieLine> Line) override;
	virtual std::shared_ptr<const Weltall::IDisplaySceneMesh> MakeSceneMesh(Weltall::FFieldSceneMesh Mesh) override;
	virtual std::shared_ptr<Weltall::IDisplayPicture> MakePicture(Weltall::FDisplayFrame Shown) override;
	virtual std::shared_ptr<Weltall::IDisplayBuffers> MakeBuffers() override;
	/** The texture mods' library, while it replaces textures. */
	virtual Weltall::IScenePictures* Packs() override;
};

/** The VRAM, the movie picture and the scene's mesh of a display frame, made by FGameDisplayDevice. */
inline const FVramTexture& VramTextureOf(const Weltall::IDisplayVram& Vram)
{
	return *static_cast<const FDisplayVram&>(Vram).Texture;
}

inline const TSharedRef<FMoviePictureTexture>& MoviePictureTextureOf(const Weltall::IDisplayMoviePicture& Picture)
{
	return static_cast<const FDisplayMoviePicture&>(Picture).Texture;
}

inline const FFieldSceneMesh& SceneMeshOf(const Weltall::IDisplaySceneMesh& Mesh)
{
	return static_cast<const FDisplaySceneMesh&>(Mesh).Kept;
}
