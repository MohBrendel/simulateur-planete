// Le sol pose dans Unreal, avec un faux moteur : repere, sens des triangles, chargement en vol, marche. Sur une petite planete inventee : sol.bin n'est pas dans le depot.
#include "Faux.h"
bool NuagesPause(APlayerController*, bool) { return false; }
void NuagesAttend(APlayerController*, bool) {}
#include <chrono>
#include <future>
// Ce que Faux.h a de trop simple pour ce fichier : de vraies matrices, des composants qui retiennent leurs points, un acteur qui sait ou il est
struct FMatrixV { FVector L[4]; FMatrixV(FVector a, FVector b, FVector c, FVector d) : L{ a, b, c, d } {} }; struct FTransformV { FMatrixV M; explicit FTransformV(FMatrixV m) : M(m) {} FVector Applique(FVector v) const { return M.L[0] * v.X + M.L[1] * v.Y + M.L[2] * v.Z + M.L[3]; } };
struct FColorV { uint8 R, G, B, A; FColorV(int r, int g, int b, int a = 255) : R(uint8(r)), G(uint8(g)), B(uint8(b)), A(uint8(a)) {} static const FColorV Red, White; }; inline const FColorV FColorV::Red(255, 0, 0), FColorV::White(255, 255, 255);
struct FProcMeshTangent {}; struct UEngineV { void AddOnScreenDebugMessage(int, float, FColorV, FString s) { puts(*s); } }; static UEngineV* GEngineV = new UEngineV;
template<class T> struct TArrayV : std::vector<T> { void Reserve(int32 n) { this->reserve(n); } void Add(const T& x) { this->push_back(x); } void Append(const T* p, int32 n) { this->insert(this->end(), p, p + n); } int32 Num() const { return int32(this->size()); } };
struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };
template<class T> struct TFutureV { std::shared_ptr<std::future<T>> f; T v; bool IsReady() const { return f->wait_for(std::chrono::seconds(0)) == std::future_status::ready; } void Wait() const { f->wait(); } const T& Get() { v = f->get(); return v; } };
template<class F> auto AsyncV(EAsyncExecution, F f) { using T = decltype(f()); return TFutureV<T>{ std::make_shared<std::future<T>>(std::async(std::launch::async, f)), T() }; }
struct UProceduralMeshComponent : USceneComponent
{
	static inline int nb = 0; FTransformV t{ FMatrixV({}, {}, {}, {}) }; TArrayV<FVector> P; UProceduralMeshComponent() { ++nb; } void SetCollisionEnabled(ECollisionEnabled::Type) {} void SetCastShadow(bool) {} void SetVisibility(bool, bool = false) {} void SetRelativeTransform(FTransformV x) { t = x; }
	using V2 = TArrayV<FVector2D>; void CreateMeshSection(int32 s, const TArrayV<FVector>& p, const TArrayV<int32>&, const TArrayV<FVector>& n, const V2& u, const TArrayV<FColorV>&, const TArrayV<FProcMeshTangent>&, bool) { assert(!s && p.Num() == n.Num() && p.Num() == u.Num()); P = p; }
	void CreateMeshSection(int32 s, const TArrayV<FVector>& p, const TArrayV<int32>&, const TArrayV<FVector>& n, const V2& a, const V2& b, const V2& d, const V2& e, const TArrayV<FColorV>& c, const TArrayV<FProcMeshTangent>&, bool) { assert(!s && p.Num() == n.Num() && p.Num() == c.Num()); for (const V2* u : { &a, &b, &d, &e }) assert(u->Num() == p.Num()); for (int32 i = 0; i < p.Num(); ++i) assert(a[i].X >= 0. && a[i].X < 7. && a[i].Y >= 0. && a[i].Y <= 1. && b[i].X >= 0. && b[i].X <= 1. && b[i].Y >= 0. && b[i].Y <= 1. && d[i].X >= 0. && d[i].X <= 1.); P = p; }
	void SetMaterial(int32, UMaterialInterface*) {} void RegisterComponent() {} void DestroyComponent() { --nb; delete this; }
};
struct APlayerCameraManagerV { FVector ou; FVector GetCameraLocation() const { return ou; } }; static APlayerCameraManagerV Cam; struct UGameplayStaticsV { static APlayerCameraManagerV* GetPlayerCameraManager(void*, int) { return &Cam; } };
struct ADefaultPawnV : ADefaultPawn { FVector ou; void SetActorLocation(FVector v) { ou = v; } FVector GetActorLocation() const { return ou; } };
#define FMatrix FMatrixV
#define FTransform FTransformV
#define FColor FColorV
#define GEngine GEngineV
#define TArray TArrayV
#define TFuture TFutureV
#define Async AsyncV
#define APlayerCameraManager APlayerCameraManagerV
#define UGameplayStatics UGameplayStaticsV
#define ADefaultPawn ADefaultPawnV
#define NUAGESVISITE_API
#undef IMPLEMENT_MODULE
#define IMPLEMENT_MODULE(a, b)
#define private public
#include "../Nuages/Source/NuagesVisite/Terrain.cpp"
#undef private
#include "../Nuages/Source/Nuages/Sol.cpp"
FString NuagesDonnees() { return DOSSIER; }
UTexture2DArray* NuagesDeroule(const TCHAR*, bool bCarreau) { assert(bCarreau); return new UTexture2DArray; }

static void Planete_()      // 1000 m d'altitude partout au nord de l'equateur, 100 m de fond au sud
{
	FILE* f = fopen(DOSSIER "/sol.bin", "wb"); const int32 t[4] = { 8192, 4096, 2048, 1024 }; fwrite("SOL1", 1, 4, f); fwrite(t, 4, 4, f); const size_t N = 8192u * 4096u, n = N / 16; std::vector<int16_t> h(N, 2000); std::fill(h.begin() + N / 2, h.end(), int16_t(-200)); fwrite(h.data(), 2, N, f);
	std::vector<uint8_t> z(N, 0); for (int k = 0; k < 5; ++k) fwrite(z.data(), 1, N, f); std::vector<uint8_t> c(n, 15); fwrite(c.data(), 1, n, f); c.assign(n, 100); fwrite(c.data(), 1, n, f); c.assign(n, 5); fwrite(c.data(), 1, n, f); z.assign(N / 4 * 3, 128); fwrite(z.data(), 1, z.size(), f); std::vector<float> v(360 * 720 * 4, .5f); fwrite(v.data(), 4, v.size(), f); fclose(f);
}

int main()
{
	Planete_(); const Terrain& Sol = NuagesLeSol(); assert(Sol.C.L);
	// Le repere : l'est est en X, le nord en -Y ; la pose des morceaux rend le meme point que le calcul direct
	const D3 A = Unite(D3{ .6, .5, .4 }); const FAxes Ax(A); const D3 P = Unite(A + D3{ .001, .002, -.001 }) * (R + 800.); const FVector V = Monde(Ax, P); assert(Long(Planete(Ax, V) - P) < 1e-6 && std::fabs(Dot(Ax.Haut, Ax.Est)) < 1e-12 && Ax.Sud.z < 0.);
	const D3 Ce = Unite(A + D3{ .0005, 0., 0. }) * R, D = P - Ce; const FVector W = Place(Ax, Ce).Applique(FVector(D.x, -D.y, D.z) * 100.); assert((W - V).Size() < 1e-3); const FTransform T = Place(Ax, Ce); assert(FVector::DotProduct(FVector::CrossProduct(T.M.L[0], T.M.L[1]), T.M.L[2]) > .999);      // rotation, pas un miroir
	// Unreal voit de face un triangle dont (P1 - P2) ^ (P0 - P2) sort du sol
	{ const auto M = Prepare({ 2, 9, 100, 300 }); int faux = 0; for (int32 i = 0; i < 64 * 64 * 6; i += 3) { const FVector a = M->P[M->T[i]], b = M->P[M->T[i + 1]], c = M->P[M->T[i + 2]]; faux += FVector::DotProduct(FVector::CrossProduct(b - c, a - c), M->N[M->T[i]]) <= 0.; } assert(!faux); }
	// Le vol : on descend tout droit, on se pose, puis on court ; les morceaux suivent et ne s'accumulent pas
	ANuagesVisiteur J; ANuagesTerrain S; UMaterialInterface Matiere; S.MatiereSol = &Matiere; S.BeginPlay(); { auto* M = static_cast<UMaterialInstanceDynamic*>(static_cast<UMaterialInterface*>(S.MatiereSol)); assert(S.MatiereSol != &Matiere && M->images.count("Ton") && M->images.count("Pente")); } J.Vole(0., FVector(0., 0., 0.), 0., 0., 1.);
	for (int i = 0; i < 2600; ++i)
	{
		if (!J.bPied) J.Vole(1 / 60., FVector(0., 0., -1.), 0., 0., 1.); else J.Marche(1 / 60., FVector(1., 0., 0.), .2, 0., true); Cam.ou = J.GetActorLocation(); if (i % 4 == 0) S.Tick(1 / 60.f); assert(Cam.ou.Size() < 1e10);
		if (i > 2100) assert(J.bPied && J.Hauteur > -.5 && J.Hauteur < 4.);      // on tombe parfois d'un rocher
	}
	do { S.Tick(1 / 60.f); for (auto& c : S.Chantiers) c.Travail.Wait(); } while (!S.Chantiers.empty());      // le temps que tout arrive
	int vus = 0, fond = 0; double sol = 0., mieux = 1e30; for (auto& p : S.Poses) if (p.second.bVisible) { ++vus; fond = std::max(fond, p.first.n); const auto* C = p.second.Maille; if (p.first.n > 15) for (int32 k = 0; k < 65 * 65; ++k) { const FVector q = C->t.Applique(C->P[k]); const double d = std::hypot(q.X - Cam.ou.X, q.Y - Cam.ou.Y); if (d < mieux) { mieux = d; sol = q.Z; } } }
	printf("au sol : %d morceaux montres, etage %d ; pied a %.2f m du sol\n", vus, fond, (Cam.ou.Z - sol) / 100. - OEIL); fflush(stdout); assert(vus > 150 && vus < 1500 && fond == FIN && std::fabs((Cam.ou.Z - sol) / 100. - OEIL) < .5);
	const int32 avant = UProceduralMeshComponent::nb;
	// A pied : 1,4 m/s a plat ; on saute et on retombe ; on arrive au lieu choisi, et l'ecran de chargement attend le sol
	{
		ANuagesVisiteur M; NuagesArrivee() = { true, 0.f, 0.f }; M.BeginPlay(); assert(M.bPied && M.bAttend && Long(Unite(M.Ou) - NuagesAncre()) * R < .01 && M.Site == 0.); const D3 O = M.Ou; for (int i = 0; i < 660; ++i) M.Marche(1 / 60., FVector(1., 0., 0.), 0., 0., false);
		const double fait = Long(M.Ou - O); printf("a pied : %.1f m en 11 s\n", fait); assert(fait > 11. && fait < 16.5); const double Z = M.Pieds; double haut = 0.; for (int i = 0; i < 120; ++i) { M.Marche(1 / 60., FVector(0., 0., i == 0), 0., 0., false); haut = std::max(haut, M.Pieds - Z); } assert(haut > .35 && haut < .6 && !M.bAir);
		ANuagesTerrain Q; Q.BeginPlay(); Cam.ou = M.GetActorLocation(); Q.Tick(.02f); assert(NuagesArrivee().Sol < 1.f); for (int i = 0; i < 4000 && NuagesArrivee().Sol < 1.f; ++i) { for (auto& c : Q.Chantiers) c.Travail.Wait(); Q.Tick(.02f); } printf("arrivee : %zu morceaux\n", Q.Poses.size()); assert(NuagesArrivee().Sol == 1.f); Q.EndPlay(EEndPlayReason::Quit);
	}
	// La houle : l'ecart-type annonce, presque rien au bord, et l'eau de la mer a part du sol
	{
		const float V = 8.f, F = NuagesMer::HouleForce(V, 0.f); double s = 0., s2 = 0., bord = 0.; for (int i = 0; i < 40000; ++i) { const float x = 7.3f * float(i), y = 3.1f * float(i % 977); const double h = NuagesMer::Houle(x, y, .1f * float(i), .8f, .6f, V, 50.f, 0.f); s += h; s2 += h * h; bord = std::max(bord, std::fabs(double(NuagesMer::Houle(x, y, .1f * float(i), .8f, .6f, V, 0.f, 0.f)))); }
		s /= 40000.; s2 = std::sqrt(s2 / 40000. - s * s); printf("houle : moyenne %.3f m, ecart-type %.3f pour %.3f voulu, au bord %.2f m\n", s, s2, F, bord); assert(std::fabs(s) < .03 && std::fabs(s2 / F - 1.) < .15 && bord < .2);
		{ ANuagesTerrain Q; Q.Mer = nullptr; NuagesArrivee().Vent[0] = -6.f; NuagesArrivee().Vent[1] = 8.f; Q.Souffle(); const auto& W = NuagesMer::Temps(); assert(W.V == 10.f && W.X < -.59f && W.Y < -.79f); }      // vers l'ouest et le nord
		const auto M = Prepare({ 5, 6, 30, 30 }); assert(M->Te.Num() > 0 && M->Ue.Num() == M->Pe.Num() && M->Ue[0].X > 50. && M->Ue[0].Y == 0.);
		ANuagesVisiteur N; N.Ou = Unite(D3{ .5, .5, -.6 }) * (R + .3); N.Cap = { 0., 0., 1. }; N.SePose(); double haut = 0.; for (int i = 0; i < 900; ++i) { NuagesMer::Temps().T += 1 / 60.f; N.Marche(1 / 60., FVector(0., 0., 0.), 0., 0., false); haut = std::max(haut, N.Onde); } printf("a la nage : souleve de %.2f m\n", haut); fflush(stdout); assert(haut > .05 && haut < 3. && std::fabs(N.Pieds + 1.5) < .01);
	}
	// Les pierres : sur une face, le monde retrouve la meme, on ne traverse pas les grosses et on monte sur les petites
	{
		int n = 0, arret = 0, monte = 0; for (int i = 0; i < 400000 && (arret < 4 || monte < 4); ++i) { const int e = 21 + i % 4; Pierre r, r2; const Cle c{ 4, e, (1 << (e - 1)) + i * 7, (1 << (e - 1)) + i * 3 }; if (!Tombe(Sol, c, r)) continue; ++n; assert(Tombe(Sol, c, r2) && r.D == r2.D && r.D <= 2.f * JOINT[r.sol.roche]);
			const float dessus = Pied(Sol, r.n) - r.sol.h; assert(dessus > .8f * r.haut); ANuagesVisiteur M; const FAxes B(r.n); M.Ou = Unite(r.n - B.Est * (3. / R)) * (R + Sol.Altitude(r.n) + OEIL + .3); M.Cap = B.Est; M.bPied = true; M.SePose(); M.Pieds = Pied(Sol, Unite(M.Ou)); double pres = 9.; for (int k = 0; k < 300; ++k) { M.Marche(1 / 60., FVector(1., 0., 0.), 0., 0., false); pres = std::min(pres, Long(Unite(M.Ou) - r.n) * R); assert(!std::isnan(M.Ou.x)); }
			if (dessus > .8f && pres > .2) ++arret; else if (dessus < .3f && pres < .2) ++monte; }
		printf("pierres : %d essayees, %d arretent, %d s'enjambent\n", n, arret, monte); fflush(stdout); assert(arret > 3 && monte > 3);
	}
	UProceduralMeshComponent::nb = avant; J.Ou = Unite(J.Ou) * (R + 3e6); J.Vole(0., FVector(0., 0., 0.), 0., 0., 1.); Cam.ou = J.GetActorLocation(); for (int i = 0; i < 700; ++i) { S.Tick(1 / 60.f); for (auto& c : S.Chantiers) c.Travail.Wait(); }
	printf("en memoire : %d au sol, %d apres etre remonte\n", avant, UProceduralMeshComponent::nb); assert(avant < 2500 && UProceduralMeshComponent::nb < 300);      // ce qui ne sert plus est rendu
	const double T0 = J.Site; J.Vole(1 / 60., FVector(), 90., 200., 1.); assert(J.Site == 89. && T0 < 89.); S.EndPlay(EEndPlayReason::Quit); remove(DOSSIER "/sol.bin"); puts("Tout est bon.");
}
