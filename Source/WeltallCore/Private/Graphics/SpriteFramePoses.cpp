#include "Graphics/SpriteFramePoses.h"

#include "Graphics/PackIndex.h"
#include "Graphics/SpriteFrameParts.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	namespace
	{
		using FPoint = std::array<float, 2>;

		/** A flat map from a frame's own pixels to the space of its first part. */
		struct FFlatMap
		{
			FPoint Origin{};
			FPoint Across{};
			FPoint Down{};

			FPoint At(const FPoint& Pixel) const
			{
				return {Origin[0] + Across[0] * Pixel[0] + Down[0] * Pixel[1], Origin[1] + Across[1] * Pixel[0] + Down[1] * Pixel[1]};
			}

			/** How long a pixel is in that space. */
			float Unit() const { return (std::hypot(Across[0], Across[1]) + std::hypot(Down[0], Down[1])) / 2.0f; }
		};

		struct FPlacedPoint
		{
			FPoint Pixel{};
			FPoint Place{};
		};

		/** The map that takes each pixel nearest its place, by least squares. None for pixels on one line, or a map that would squash a picture. */
		std::optional<FFlatMap> MapOf(std::span<const FPlacedPoint> Points)
		{
			constexpr float LeastShare = 0.6f;
			constexpr float LeastSpread = 1.0e-3f;
			if (Points.size() < 3)
			{
				return std::nullopt;
			}
			FPoint Pixel{};
			FPoint Place{};
			const float Share = 1.0f / static_cast<float>(Points.size());
			for (const FPlacedPoint& Point : Points)
			{
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Pixel[Axis] += Point.Pixel[Axis] * Share;
					Place[Axis] += Point.Place[Axis] * Share;
				}
			}
			float XX = 0.0f;
			float XY = 0.0f;
			float YY = 0.0f;
			FPoint X{};
			FPoint Y{};
			for (const FPlacedPoint& Point : Points)
			{
				const float DX = Point.Pixel[0] - Pixel[0];
				const float DY = Point.Pixel[1] - Pixel[1];
				XX += DX * DX;
				XY += DX * DY;
				YY += DY * DY;
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					X[Axis] += DX * (Point.Place[Axis] - Place[Axis]);
					Y[Axis] += DY * (Point.Place[Axis] - Place[Axis]);
				}
			}
			const float Spread = XX * YY - XY * XY;
			if (Spread <= LeastSpread * (XX + YY) * (XX + YY))
			{
				return std::nullopt;
			}
			FFlatMap Map;
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Map.Across[Axis] = (X[Axis] * YY - Y[Axis] * XY) / Spread;
				Map.Down[Axis] = (Y[Axis] * XX - X[Axis] * XY) / Spread;
				Map.Origin[Axis] = Place[Axis] - Map.Across[Axis] * Pixel[0] - Map.Down[Axis] * Pixel[1];
			}
			const float Wide = std::hypot(Map.Across[0], Map.Across[1]);
			const float High = std::hypot(Map.Down[0], Map.Down[1]);
			if (Wide <= 0.0f || std::min(Wide, High) < LeastShare * std::max(Wide, High))
			{
				return std::nullopt;
			}
			return Map;
		}

		/** How far the map takes the pixels from their places on the average, in pixels. */
		float OffBy(const FFlatMap& Map, std::span<const FPlacedPoint> Points)
		{
			float Off = 0.0f;
			for (const FPlacedPoint& Point : Points)
			{
				const FPoint At = Map.At(Point.Pixel);
				Off += std::hypot(At[0] - Point.Place[0], At[1] - Point.Place[1]);
			}
			return Off / static_cast<float>(Points.size()) / Map.Unit();
		}

		/** A part as it is shown: the digest of its texels and the way that gives it, and its number among them all. */
		struct FShownPart
		{
			uint64 Shown = 0;
			uint8 Way = 0;
			std::size_t Number = 0;
		};

		std::vector<FShownPart> ShownParts(const FVram& Vram, std::span<const FSpriteFramePart> Parts, EVramUnits Whose)
		{
			constexpr float LeastArea = 1.0e-3f;
			std::vector<FShownPart> Shown;
			std::vector<uint16> Texels;
			for (std::size_t Number = 0; Number < Parts.size(); ++Number)
			{
				const FSpriteFramePart& Part = Parts[Number];
				const FSpriteCorners& At = Part.Corners;
				if (std::abs((At[1][0] - At[0][0]) * (At[2][1] - At[0][1]) - (At[1][1] - At[0][1]) * (At[2][0] - At[0][0])) < LeastArea)
				{
					continue;
				}
				ReadSpritePart(Vram, Part, false, false, Texels, Whose);
				FShownPart& Each = Shown.emplace_back();
				Each.Number = Number;
				for (uint8 Way = 0; Way < 4; ++Way)
				{
					const uint64 Hash = HashSpriteTexels(Texels, Part.Width, Part.Height, (Way & 1) != 0, (Way & 2) != 0);
					if (Way == 0 || Hash < Each.Shown)
					{
						Each.Shown = Hash;
						Each.Way = Way;
					}
				}
			}
			return Shown;
		}

		uint64 HashOfParts(std::span<const FShownPart> Shown)
		{
			std::vector<uint64> Hashes;
			for (const FShownPart& Part : Shown)
			{
				Hashes.push_back(Part.Shown);
			}
			std::sort(Hashes.begin(), Hashes.end());
			uint64 Hash = PackHashNumber(Hashes.size(), 4, PackHashStart);
			for (const uint64 Part : Hashes)
			{
				Hash = PackHashNumber(Part, 8, Hash);
			}
			return Hash;
		}

		/** Which of the frame's parts each shown one is, each of them once; empty when one is none of them. */
		std::vector<const FSpriteFramePose::FPart*> PartsShown(std::span<const FShownPart> Shown, const FSpriteFramePose& Pose)
		{
			std::vector<const FSpriteFramePose::FPart*> Parts;
			for (const FShownPart& Each : Shown)
			{
				const auto Part = std::ranges::find_if(Pose.Parts, [&Each, &Parts](const FSpriteFramePose::FPart& Other)
				{
					return Other.Shown == Each.Shown && std::ranges::find(Parts, &Other) == Parts.end();
				});
				if (Part == Pose.Parts.end())
				{
					return {};
				}
				Parts.push_back(&*Part);
			}
			return Parts;
		}

		/** The pixels of the frame's picture at the corners of a part shown, which may show its texels turned another way than the picture has them. */
		FSpriteCorners PixelsAtCorners(const FSpriteFramePart& Part, uint8 ShownWay, const FSpriteFramePose::FPart& Drawn)
		{
			const uint8 Way = ShownWay ^ Drawn.Way;
			FSpriteCorners Pixels{};
			for (std::size_t Corner = 0; Corner < Pixels.size(); ++Corner)
			{
				const bool bLastColumn = ((Corner & 1) != 0) != Part.bFromSecondColumn;
				const bool bLastRow = ((Corner & 2) != 0) != Part.bFromSecondRow;
				Pixels[Corner] = {static_cast<float>(Drawn.Edges[bLastColumn != ((Way & 1) != 0) ? 2 : 0]), static_cast<float>(Drawn.Edges[bLastRow != ((Way & 2) != 0) ? 3 : 1])};
			}
			return Pixels;
		}

		/** How a frame's picture fits the parts shown. */
		struct FFit
		{
			const FSpriteFramePose* Pose = nullptr;
			FFlatMap Map;
			/** The share of the parts' area that lies where the map takes it. */
			float Share = 0.0f;
			float Off = 0.0f;
			/** The picture's pixels at each part's corners. */
			std::vector<FSpriteCorners> Pixels;
		};

		/** A picture that shows its parts upright: laid as most of them lie together. */
		FFit FitUpright(std::span<const FSpriteFramePart> Parts, std::span<const FShownPart> Shown, const FSpriteFramePose& Pose,
			std::span<const FSpriteFramePose::FPart* const> Drawn)
		{
			/** How far off a part may lie, in pixels, and still lie with the others. */
			constexpr float Together = 1.0f;
			FFit Fit;
			Fit.Pose = &Pose;
			std::vector<std::array<FPlacedPoint, 4>> Points(Shown.size());
			float AllArea = 0.0f;
			std::vector<float> Areas;
			for (std::size_t Each = 0; Each < Shown.size(); ++Each)
			{
				const FSpriteFramePart& Part = Parts[Shown[Each].Number];
				Fit.Pixels.push_back(PixelsAtCorners(Part, Shown[Each].Way, *Drawn[Each]));
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					Points[Each][Corner] = {Fit.Pixels.back()[Corner], Part.Corners[Corner]};
				}
				Areas.push_back(static_cast<float>((Drawn[Each]->Edges[2] - Drawn[Each]->Edges[0]) * (Drawn[Each]->Edges[3] - Drawn[Each]->Edges[1])));
				AllArea += Areas.back();
			}
			float Most = 0.0f;
			std::vector<FPlacedPoint> Agreed;
			for (const std::array<FPlacedPoint, 4>& One : Points)
			{
				const std::optional<FFlatMap> Map = MapOf(One);
				if (!Map)
				{
					continue;
				}
				float Area = 0.0f;
				std::vector<FPlacedPoint> With;
				for (std::size_t Other = 0; Other < Points.size(); ++Other)
				{
					if (OffBy(*Map, Points[Other]) <= Together)
					{
						Area += Areas[Other];
						With.insert(With.end(), Points[Other].begin(), Points[Other].end());
					}
				}
				if (Area > Most)
				{
					Most = Area;
					Agreed = std::move(With);
				}
			}
			if (const std::optional<FFlatMap> Map = MapOf(Agreed))
			{
				Fit.Map = *Map;
				Fit.Share = Most / AllArea;
				Fit.Off = OffBy(*Map, Agreed);
			}
			return Fit;
		}

		/** A picture that shows its parts turned: laid by their middles. None when they lie on one line. */
		std::optional<FFit> FitTurned(std::span<const FSpriteFramePart> Parts, std::span<const FShownPart> Shown, const FSpriteFramePose& Pose,
			std::span<const FSpriteFramePose::FPart* const> Drawn)
		{
			std::vector<FPlacedPoint> Points;
			for (std::size_t Each = 0; Each < Shown.size(); ++Each)
			{
				const FSpriteCorners& At = Parts[Shown[Each].Number].Corners;
				Points.push_back({Drawn[Each]->Middle, {(At[1][0] + At[2][0]) / 2.0f, (At[1][1] + At[2][1]) / 2.0f}});
			}
			const std::optional<FFlatMap> Map = MapOf(Points);
			if (!Map)
			{
				return std::nullopt;
			}
			return FFit{&Pose, *Map, 1.0f, OffBy(*Map, Points), {}};
		}
	}

	void FSpriteFramePoses::Add(uint64 Parts, FSpriteFramePose Pose)
	{
		Poses[Parts].push_back(std::move(Pose));
		++Count;
	}

	std::optional<FSpriteFramePoses::FFound> FSpriteFramePoses::Find(const FVram& Vram, std::span<const FSpriteQuad* const> Quads, EVramUnits Whose) const
	{
		/** The share of a sprite that has to lie as its upright picture has it for the picture to stand for all of it. */
		constexpr float MostOfIt = 0.6f;
		constexpr float AllOfIt = 0.999f;
		/** How far, in pixels, the parts' middles may lie on the average from where a turned picture has them. */
		constexpr float NearlyThere = 1.5f;
		const auto Parts = Poses.empty() ? std::nullopt : SpriteFramePartsOf(Quads);
		if (!Parts)
		{
			return std::nullopt;
		}
		const std::vector<FShownPart> Shown = ShownParts(Vram, *Parts, Whose);
		const auto Known = Shown.empty() ? Poses.end() : Poses.find(HashOfParts(Shown));
		if (Known == Poses.end())
		{
			return std::nullopt;
		}
		std::optional<FFit> Upright;
		std::optional<FFit> Turned;
		for (const FSpriteFramePose& Pose : Known->second)
		{
			const std::vector<const FSpriteFramePose::FPart*> Drawn = PartsShown(Shown, Pose);
			if (Drawn.empty())
			{
				continue;
			}
			if (Pose.bDrawnTurned)
			{
				std::optional<FFit> Fit = FitTurned(*Parts, Shown, Pose, Drawn);
				if (Fit && (!Turned || Fit->Off < Turned->Off))
				{
					Turned = std::move(Fit);
				}
				continue;
			}
			FFit Fit = FitUpright(*Parts, Shown, Pose, Drawn);
			if (!Upright || Fit.Share > Upright->Share || (Fit.Share == Upright->Share && Fit.Off < Upright->Off))
			{
				Upright = std::move(Fit);
			}
		}
		const bool bTurnedFits = Turned && (Turned->Off <= NearlyThere || !Upright);
		const bool bUprightFits = Upright && Upright->Share >= (bTurnedFits ? AllOfIt : MostOfIt);
		if (!Upright && !Turned)
		{
			return std::nullopt;
		}
		const FFit& Fit = bUprightFits || !bTurnedFits ? *Upright : *Turned;
		FFound Found;
		Found.Picture = Fit.Pose->Picture;
		if (bUprightFits || bTurnedFits)
		{
			for (std::size_t Corner = 0; Corner < Found.Corners.size(); ++Corner)
			{
				Found.Corners[Corner] = Fit.Map.At({static_cast<float>((Corner & 1) != 0 ? Found.Picture.Right : Found.Picture.Left),
					static_cast<float>((Corner & 2) != 0 ? Found.Picture.Bottom : Found.Picture.Top)});
			}
			return Found;
		}
		Found.Cuts.resize(Quads.size());
		for (std::size_t Each = 0; Each < Shown.size(); ++Each)
		{
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				const FPoint& Pixel = Fit.Pixels[Each][Corner];
				Found.Cuts[Shown[Each].Number][Corner] = {Pixel[0] - static_cast<float>(Found.Picture.Left), Pixel[1] - static_cast<float>(Found.Picture.Top)};
			}
		}
		return Found;
	}
}
