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
template<class T> struct TArrayV : std::vector<T> { void Reserve(int32 n) { this->reserve(n); } void Add(const T& x) { this->push_back(x); } void SetNum(int32 n) { this->resize(n); } void Empty() { this->clear(); } void Append(const T* p, int32 n) { this->insert(this->end(), p, p + n); } int32 Num() const { return int32(this->size()); } };
struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };
template<class T> struct TFutureV { std::shared_ptr<std::future<T>> f; T v; bool IsReady() const { return f->wait_for(std::chrono::seconds(0)) == std::future_status::ready; } void Wait() const { f->wait(); } const T& Get() { v = f->get(); return v; } };
template<class F> auto AsyncV(EAsyncExecution, F f) { using T = decltype(f()); return TFutureV<T>{ std::make_shared<std::future<T>>(std::async(std::launch::async, f)), T() }; }
struct FPrimitiveSceneProxy {}; struct FBoxV { int n = 0; FBoxV& operator+=(FVector) { ++n; return *this; } }; struct FProcMeshVertex { FVector Position, Normal; FColorV Color{ 0, 0, 0, 1 }; FVector2D UV0, UV1, UV2, UV3; }; struct FProcMeshSection { TArrayV<FProcMeshVertex> ProcVertexBuffer; TArrayV<uint32> ProcIndexBuffer; FBoxV SectionLocalBox; };
struct UProceduralMeshComponent : USceneComponent
{
	static inline int nb = 0; FTransformV t{ FMatrixV({}, {}, {}, {}) }; TArrayV<FVector> P; UProceduralMeshComponent() { ++nb; } void SetCollisionEnabled(ECollisionEnabled::Type) {} void SetCastShadow(bool) {} void SetVisibility(bool, bool = false) {} void SetRelativeTransform(FTransformV x) { t = x; }
	FProcMeshSection Part; void SetProcMeshSection(int32 s, const FProcMeshSection& x) { assert(!s && !x.ProcVertexBuffer.Num() && x.SectionLocalBox.n > 0); Part = x; } FProcMeshSection* GetProcMeshSection(int32) { return &Part; }
	virtual FPrimitiveSceneProxy* CreateSceneProxy() { assert(Part.ProcVertexBuffer.Num() == Part.SectionLocalBox.n && Part.ProcIndexBuffer.Num() % 3 == 0 && Part.ProcIndexBuffer.Num()); P.clear(); for (const auto& v : Part.ProcVertexBuffer) { P.Add(v.Position); if (v.Color.A != 1) assert(v.UV0.X >= 0. && v.UV0.X < 7. && v.UV0.Y >= 0. && v.UV0.Y <= 1. && v.UV1.X >= 0. && v.UV1.X <= 1. && v.UV1.Y >= 0. && v.UV1.Y <= 1. && v.UV2.X >= 0. && v.UV2.X <= 1.); } return reinterpret_cast<FPrimitiveSceneProxy*>(this); } void SetBoundsScale(float) {}
	void SetMaterial(int32, UMaterialInterface*) {} void RegisterComponent() { CreateSceneProxy(); assert(!Part.ProcVertexBuffer.Num() && !Part.ProcIndexBuffer.Num()); } void DestroyComponent() { --nb; delete this; }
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
#include "Remplit.h"
FString NuagesDonnees() { return DOSSIER; }
UTexture2DArray* NuagesDeroule(const TCHAR*, bool bCarreau) { assert(bCarreau); return new UTexture2DArray; }

static void Planete_()      // 1000 m d'altitude partout au nord de l'equateur, 100 m de fond au sud
{
	FILE* f = fopen(DOSSIER "/sol.bin", "wb"); const int32 t[4] = { 8192, 4096, 2048, 1024 }; fwrite("SOL2", 1, 4, f); fwrite(t, 4, 4, f); const size_t N = 8192u * 4096u, n = N / 16; std::vector<int16_t> h(N, 2000); std::fill(h.begin() + N / 2, h.end(), int16_t(-200)); h[1500u * 8192u + 6000u] = 3600; fwrite(h.data(), 2, N, f);
	std::vector<uint8_t> z(N, 0); for (int k = 0; k < 5; ++k) { const size_t v = 1500u * 8192u + 6000u; for (size_t a : { v - 8193, v - 8192, v - 8191, v - 1, v, v + 1, v + 8191, v + 8192, v + 8193 }) z[a] = k == 1 ? 5 : 0; fwrite(z.data(), 1, N, f); }      // un volcan de lave, 800 m au-dessus du reste
	std::vector<uint8_t> c(n, 15); fwrite(c.data(), 1, n, f); c.assign(n, 100); fwrite(c.data(), 1, n, f); c.assign(n, 5); fwrite(c.data(), 1, n, f); z.assign(N / 4 * 3, 128); fwrite(z.data(), 1, z.size(), f); std::vector<float> v(360 * 720 * 4, .5f); fwrite(v.data(), 4, v.size(), f); fclose(f);
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0); Planete_(); const Terrain& Sol = NuagesLeSol(); assert(Sol.C.L);
	// Le repere : l'est est en X, le nord en -Y ; la pose des morceaux rend le meme point que le calcul direct
	const D3 A = Unite(D3{ .6, .5, .4 }); const FAxes Ax(A); const D3 P = Unite(A + D3{ .001, .002, -.001 }) * (R + 800.); const FVector V = Monde(Ax, P); assert(Long(Planete(Ax, V) - P) < 1e-6 && std::fabs(Dot(Ax.Haut, Ax.Est)) < 1e-12 && Ax.Sud.z < 0.);
	const D3 Ce = Unite(A + D3{ .0005, 0., 0. }) * R, D = P - Ce; const FVector W = Place(Ax, Ce).Applique(FVector(D.x, -D.y, D.z) * 100.); assert((W - V).Size() < 1e-3); const FTransform T = Place(Ax, Ce); assert(FVector::DotProduct(FVector::CrossProduct(T.M.L[0], T.M.L[1]), T.M.L[2]) > .999);      // rotation, pas un miroir
	// Unreal voit de face un triangle dont (P1 - P2) ^ (P0 - P2) sort du sol
	{ const auto M = Prepare({ 2, 9, 100, 300 }); int faux = 0; for (int32 i = 0; i < 64 * 64 * 6; i += 3) { const FVector a(M->P[M->T[i]]), b(M->P[M->T[i + 1]]), c(M->P[M->T[i + 2]]); faux += FVector::DotProduct(FVector::CrossProduct(b - c, a - c), FVector(M->N[M->T[i]])) <= 0.; } assert(!faux); }
	// Le vol : on descend tout droit, on se pose, puis on court ; les morceaux suivent et ne s'accumulent pas
	ANuagesVisiteur J; ANuagesTerrain S; UMaterialInterface Matiere; S.MatiereSol = &Matiere; S.BeginPlay(); { auto* M = static_cast<UMaterialInstanceDynamic*>(static_cast<UMaterialInterface*>(S.MatiereSol)); assert(S.MatiereSol != &Matiere && M->images.count("Ton") && M->images.count("Pente") && M->images.count("Teinte")); } J.Vole(0., FVector(0., 0., 0.), 0., 0., 1.);
	int envois = 0, attendent = 0; for (int i = 0; i < 2600; ++i)
	{
		if (const D3 n = Unite(Planete(FAxes(NuagesAncre()), Cam.ou)); i == 2060) while (!ManquentLoin(Sol, n, 60000.).empty() || !Manquent(Sol, n, 9000.).empty()) { S.Tick(1 / 60.f); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }      // comme derriere l'ecran de chargement : le pays autour est creuse avant qu'on y marche
		if (!J.bPied) J.Vole(1 / 60., FVector(0., 0., -1.), 0., 0., 1.); else J.Marche(1 / 60., FVector(1., 0., 0.), .2, 0., true); Cam.ou = J.GetActorLocation(); if (i % 4 == 0) S.Tick(1 / 60.f); assert(Cam.ou.Size() < 1e10);
		if (i > 2100) assert(J.bPied && J.Hauteur > -.5 && J.Hauteur < 4.);      // on tombe parfois d'un rocher
		if (i > 2100 && i % 4 == 0)      // peu de points envoyes par image, et jamais de trou : un morceau qui attend son tour est encore couvert par l'ancien
		{
			envois = std::max(envois, S.Envoi);
			for (auto& p : S.Poses) if (p.first.n > 14 && p.second.Vu == S.Image && !p.second.bVisible) { ++attendent; bool couvert = false; for (auto& q : S.Poses) { const Cle &a = p.first, &b = q.first; const int d = std::abs(a.n - b.n); const Cle &g = a.n < b.n ? a : b, &k = a.n < b.n ? b : a; couvert |= q.second.bVisible && a.f == b.f && k.i >> d == g.i && k.j >> d == g.j; } assert(couvert); }
		}
	}
	do { S.Tick(1 / 60.f); for (auto& c : S.Chantiers) c.Travail.Wait(); for (auto& c : S.Tailles) c.Travail.Wait(); } while (!S.Chantiers.empty() || !S.Tailles.empty());      // le temps que tout arrive, et que les pieds retrouvent le sol, que l'erosion a change
	for (int i = 0; i < 60; ++i) S.Tick(1 / 60.f); printf("a pied : au plus %d k points envoyes dans une image, %d attentes\n", envois / 1000, attendent); assert(envois > 0);
	assert(Sol.Fins.Nombre > 8); for (auto& p : S.Poses) assert(!p.second.bVisible || !p.second.bVieux);
	{	// Une grille tordue, puis redressee : chaque point revient a sa place
		Bassin G(200, 130.f); G.Tord(1e5, -2e5, 27, 3200.); std::vector<float> x(200 * 200), u, v; float pire = 0.f, plus = 0.f; for (int k = 0; k < 200 * 200; ++k) { x[k] = (k % 200 + .5f) * 130.f + G.dx[k]; plus = std::max(plus, std::fabs(G.dx[k])); } G.Retrouve(u, v);
		const std::vector<float> y = Lit(x, 200, u, v); for (int k = 0; k < 400 * 400; ++k) if (const int i = k % 400, j = k / 400; std::min({ i, j, 399 - i, 399 - j }) > 2) pire = std::max(pire, std::fabs(y[k] - (i + .5f) * 65.f)); printf("grille tordue de %.0f m, redressee a %.1f m pres\n", plus, pire); assert(plus > 200.f && pire < 20.f);
	}
	for (int k = 0; k < 2000; ++k)      // a des milliers de km de l'origine, les fractures gardent leur ecart : 100 m y font toujours une centaine de metres
	{
		const double x = 1e7 * (Sort(k, 1, 1) - .5), y = 1e7 * (Sort(k, 2, 1) - .5); double a, b, c, d; Fractures(x, y, 7, a, b); Fractures(x + 100., y, 7, c, d); const double l = std::hypot(c - a, d - b); assert(l > 15. && l < 250.);
	}
	{	// Deux carreaux voisins, calcules chacun de son cote, se rejoignent ; le meme calcul rend le meme sol ; les montagnes gardent leur altitude
		double ecart = 0., moyenne = 0.; int n = 0, m = 0; for (int j = 0; j < 512; ++j) for (int i = 0; i < 511; ++i) for (int f = 0; f < 6; ++f) { const Carreau *a = Sol.Fins.Lit(f, i, j), *b = a ? Sol.Fins.Lit(f, i + 1, j) : nullptr; if (!b) continue; for (int v = 20; v < 600; v += 20) { float z, y, x, w, g, q, o; a->Lis(600., v, 1.f, z, x, w, g, q, o); b->Lis(0., v, 1.f, y, x, w, g, q, o); ecart += std::fabs(z - y); ++n; } }
		for (int j = 0; j < 512; ++j) for (int i = 0; i < 512; ++i) for (int f = 0; f < 6; ++f) if (const Carreau* a = Sol.Fins.Lit(f, i, j)) { for (const uint8_t e : a->eboulis) assert(e <= 4 * 46); for (int v = 10; v < 600; v += 20) for (int u = 10; u < 600; u += 20) { float z, x, w, g, q, o; a->Lis(u, v, 30.f, z, x, w, g, q, o); moyenne += z - Sol.C.Lis(Direction(f, -Pi / 4. + (i + u / 600.) * Carreau::COTE_M / R, -Pi / 4. + (j + v / 600.) * Carreau::COTE_M / R)).h; ++m; } }      // un eboulis n'est qu'une couche : il a deja fait des montagnes en pyramide
		printf("erosion : %.1f m entre voisins sur %d points, %.0f m de difference avec la carte en moyenne\n", ecart / n, n, moyenne / m); assert(n > 100 && ecart / n < 8. && std::fabs(moyenne / m) < 60.);
		const auto& q = Sol.Fins.Garde[0]; int f = 0, i = 0, j = 0; for (f = 0; f < 6; ++f) { bool ok = false; for (j = 0; j < 512 && !ok; ++j) for (i = 0; i < 512 && !ok; ++i) ok = Sol.Fins.Lit(f, i, j) == q.get(); if (ok) break; } assert(f < 6 && Taille_(Sol, f, i - 1, j - 1)->h[0] == q->h[0]);
	}
	{	// Pareil pour les grands carreaux, et ils gardent l'altitude de la carte
		int f = -1, i = 0, j = 0; for (int k = 0; k < 6 * 64 * 63 && f < 0; ++k) if (Sol.Vastes.Lit(k / 4032, k % 63, k / 63 % 64)) { f = k / 4032; i = k % 63; j = k / 63 % 64; } assert(f >= 0); const Carreau* a = Sol.Vastes.Lit(f, i, j); const auto b = Etend(Sol.C, f, i + 1, j); assert(Etend(Sol.C, f, i, j)->h[0] == a->h[0]);
		double ecart = 0., moyenne = 0.; for (int v = 10; v < 600; v += 10) { float z, y, x, w, g, q, o; a->Lis(600., v, 1.f, z, x, w, g, q, o); b->Lis(0., v, 1.f, y, x, w, g, q, o); ecart += std::fabs(z - y) / 59.; for (int u = 5; u < 600; u += 10) { a->Lis(u, v, 1.f, z, x, w, g, q, o); moyenne += (z - Sol.C.Lis(Direction(f, -Pi / 4. + (i + u / 600.) * 8. * Carreau::COTE_M / R, -Pi / 4. + (j + v / 600.) * 8. * Carreau::COTE_M / R)).h) / (59. * 60.); } }
		printf("grandes vallees : %.1f m entre voisins, %.0f m de difference avec la carte en moyenne\n", ecart, moyenne); assert(ecart < 40. && std::fabs(moyenne) < 60.);
	}
	{	// L'eau douce : une riviere ne remonte jamais, son debit ne baisse pas vers l'aval, la surface d'un lac est plate. Et les aretes portent des blocs
		size_t biefs = 0, lacs = 0; for (const auto& c : Sol.Fins.Garde) { biefs += c->Biefs.size(); for (const auto& b : c->Biefs) assert(b.w <= b.z + .01f && b.p >= .9f * b.q && b.c >= 0.f && b.c <= 6.f); for (size_t k = 1; k < c->lac.size(); ++k) if (k % Carreau::M && c->lac[k] > -1e8f) { ++lacs; assert(c->lac[k - 1] < -1e8f || std::fabs(c->lac[k] - c->lac[k - 1]) < 400.f); } }
		Terrain T; T.C = Sol.C; auto c = std::make_shared<Carreau>(); constexpr int N = Carreau::N + 400; std::vector<float> h(N * N), rien(N * N, 0.f); for (int k = 0; k < N * N; ++k) h[k] = 9000.f - .9f * float(Carreau::PAS) * std::abs(k % N - N / 2); c->Pose(h, rien, rien, N); c->lac.assign(Carreau::M * Carreau::M, -1e9f); c->Range(); T.Fins.Pose(4, 256, 256, c);      // un toit : son arete est au milieu du carreau
		int pris = 0, n = 0, tenus = 0; for (int i = 0; i < 20000; ++i) { const int e = 21, t = 1 << (e - 9); Pierre r; if (Tombe(T, Cle{ 4, e, 256 * t + t / 2 + i % 11 - 5, 256 * t + t / 4 + i / 11 }, r)) { ++n; pris += r.pris; if (r.tenu) { ++tenus; D3 x, y; Couche(r, 4, r.debout, x, y); assert(std::fabs(Dot(x, y)) < 1e-6 && std::fabs(Long(x) - 1.) < 1e-6 && Dot(r.pente, r.n) > -.2 && r.sol.paroi > 0.f); if (tenus % 40 == 0) assert(Pied(T, r.n) < r.sol.h + 25.f); } } }      // un bloc de paroi suit le versant, et l'on marche dessus
		assert(tenus > 50);
		printf("eau douce : %zu bouts de riviere, %zu points de lac ; %d blocs d'arete sur %d pierres\n", biefs, lacs, pris, n); assert(biefs > 50 && pris > 50);
	}
	{	// Un volcan : son bord domine le fond du cratere et le pied. Un dome de granite sort de l'erosion, un plateau a des bancs
		assert(Sol.C.Volcans.size() == 1); const D3 n = Sol.C.Volcans[0].n; Terrain T; T.C = Sol.C; Remplit(T, n, 1.);
		auto Autour = [&](double d) { float m = -1e9f; const D3 e = Unite(D3{ -n.y, n.x, 0. }), o = Croix(n, e); for (int k = 0; k < 24; ++k) m = std::max(m, T.Lis(Unite(n + (e * std::cos(k * Pi / 12.) + o * std::sin(k * Pi / 12.)) * (d / R)), 33.f).h); return m; }; float bord = -1e9f; for (double d = 100.; d < 500.; d += 50.) bord = std::max(bord, Autour(d));
		const float fond_ = T.Lis(n, 33.f).h, pied = Autour(3500.); printf("volcan : bord a %.0f m, fond du cratere %.0f m plus bas, pied %.0f m plus bas\n", bord, bord - fond_, bord - pied); assert(bord > fond_ + 40.f && bord > pied + 200.f);
			// L'etage a 4 m, sur le flanc du volcan : pareil d'un calcul a l'autre, d'accord avec le voisin et avec le relief a 33 m. Un pays plat n'en a pas
		assert(Sol.Pres.Nombre > 4); int f = 0; while (Dot(n, LaFace(f).n) < .58) ++f; const double t = Carreau::COTE_M / 8., q = Dot(n, LaFace(f).n); const int I = int((std::atan(Dot(n, LaFace(f).u) / q) + Pi / 4.) * R / t), J = int((std::atan(Dot(n, LaFace(f).v) / q) + Pi / 4.) * R / t); const auto a = Affine(T, f, I, J), b = Affine(T, f, I + 1, J); assert(!a->h[0].empty() && !b->h[0].empty() && Affine(T, f, I, J)->h[0] == a->h[0]);
		double ecart = 0., loin = 0., raide = 0.; for (int v = 0; v < 600; ++v) { float z, y, x, w, g, k, o; a->Lis(600., v, 1.f, z, x, w, g, k, o); b->Lis(0., v, 1.f, y, x, w, g, k, o); Lieu l; float h = 0.f; T.Creuse(f, -Pi / 4. * R + (I + 1) * t, -Pi / 4. * R + (J + v / 600.) * t, l, 30.f, h, x, w, false); ecart += std::fabs(z - y) / 600.; loin += std::fabs(z - h) / 600.; raide += std::fabs(a->h[0][size_t(v + 64) * Carreau::M + 300] - a->h[0][size_t(v + 64) * Carreau::M + 301]) / 600.; }
		printf("etage a 4 m : %.1f m entre voisins, %.1f m avec le relief a 33 m, %.1f m de denivele d'un point a l'autre\n", ecart, loin, raide); assert(ecart < 3. && loin < 30. && raide > .3 && raide < 6.);
		{ const int g0 = PATINE[GRANITE][0], l0 = PATINE[4][0]; FILE* o = std::fopen(DOSSIER "/patine.txt", "w"); std::fputs("granite 0.5 1 1\n", o); std::fclose(o); Terrain::Apprend(DOSSIER "/patine.txt"); assert(PATINE[GRANITE][0] == g0 / 2 && PATINE[4][0] == l0); Terrain::Apprend(DOSSIER "/rien.txt"); assert(PATINE[GRANITE][0] == g0); }      // une couleur apprise ne touche que sa roche
		T.Pres.Pose(f, I, J, a); Lieu l; l.roche = GRANITE; { float h = 0.f, x = 0.f, y = 0.f; T.Creuse(f, -Pi / 4. * R + (I + .5) * t, -Pi / 4. * R + (J + .5) * t, l, 4.f, h, x, y); float z, g, k, o; a->Lis(300., 300., 32.f, z, x, y, g, k, o); assert(l.net == 1.f && std::fabs(z - h) < 1e-2f); }
		int massif = 0, tous = 0; Lieu g; g.roche = GRANITE; for (int k = 0; k < 4000; ++k) { const float m = Massif(k * 731., k * 377., 7, g); tous += m > .5f; massif += m > 0.f && m < 1.f; } assert(tous > 400 && tous < 3000 && massif > 100); g.roche = 23; g.rude = 200.f; assert(Plateau(g) == 1.f); g.rude = 900.f; assert(Plateau(g) == 0.f);
	}
	for (int i = 0; i < 90; ++i) J.Marche(1 / 60., FVector(0., 0., 0.), 0., 0., false); Cam.ou = J.GetActorLocation();
	int vus = 0, fond = 0; double sol = 0., mieux = 1e30; for (auto& p : S.Poses) if (p.second.bVisible) { ++vus; fond = std::max(fond, p.first.n); const auto* C = p.second.Maille; if (p.first.n > 15) for (int32 k = 0; k < 65 * 65; ++k) { const FVector q = C->t.Applique(C->P[k]); const double d = std::hypot(q.X - Cam.ou.X, q.Y - Cam.ou.Y); if (d < mieux) { mieux = d; sol = q.Z; } } }
	D3 la = Unite(Planete(FAxes(NuagesAncre()), Cam.ou)); const double pierre = Pied(Sol, la) - Sol.Sous(la, .15f).h, pied = (Cam.ou.Z - sol) / 100. - OEIL;      // on marche aussi sur les pierres, que ce sol ne contient pas
	printf("au sol : %d morceaux montres, etage %d ; pied a %.2f m du sol, sur %.2f m de pierre\n", vus, fond, pied, pierre); assert(vus > 150 && vus < 1500 && fond == FIN && std::fabs(pied - pierre) < .5);
	const int32 avant = UProceduralMeshComponent::nb;
	{	// On oublie les carreaux quittes, sans perdre les autres ni boucler quand toutes les cases ont deja servi
		Carreaux c; for (int i = 0; i < 3000; ++i) { assert(c.Pose(i % 6, i % 512, i / 512, std::make_shared<Carreau>())); if (i % 100 == 99) c.Oublie([i](int f, int x, int y) { assert(f == (y * 512 + x) % 6); return y * 512 + x < i - 50; }); }
		assert(c.Nombre == 51 && c.Garde.size() == 51 && c.Morts.size() == 2949 && !c.Lit(0, 0, 0) && !c.Lit(5, 500, 500)); for (int i = 2949; i < 3000; ++i) assert(c.Lit(i % 6, i % 512, i / 512)); for (int i = 0; i < 101; ++i) c.Oublie([](int, int, int) { return false; }); assert(c.Morts.empty() && c.Nombre == 51);
	}
	// A pied : 1,4 m/s a plat ; on saute et on retombe ; on arrive au lieu choisi, et l'ecran de chargement attend le sol
	{
		ANuagesVisiteur M; NuagesArrivee() = { true, 0.f, 0.f }; M.BeginPlay(); assert(M.bPied && M.bAttend && Long(Unite(M.Ou) - NuagesAncre()) * R < .01 && M.Site == 0.); const D3 O = M.Ou; for (int i = 0; i < 660; ++i) M.Marche(1 / 60., FVector(1., 0., 0.), 0., 0., false);
		const double fait = Long(M.Ou - O); printf("a pied : %.1f m en 11 s\n", fait); assert(fait > 11. && fait < 16.5); for (int i = 0; i < 60; ++i) M.Marche(1 / 60., FVector(0., 0., 0.), 0., 0., false); const double Z = M.Pieds; double haut = 0.; for (int i = 0; i < 120; ++i) { M.Marche(1 / 60., FVector(0., 0., i == 0), 0., 0., false); haut = std::max(haut, M.Pieds - Z); } printf("saut : %.2f m, en l'air %d\n", haut, M.bAir); assert(haut > .35 && haut < .6 && !M.bAir);
		ANuagesTerrain Q; Q.BeginPlay(); Cam.ou = M.GetActorLocation(); Q.Tick(.02f); assert(NuagesArrivee().Sol < 1.f); for (int i = 0; i < 4000 && NuagesArrivee().Sol < 1.f; ++i) { for (auto& c : Q.Chantiers) c.Travail.Wait(); for (auto& c : Q.Tailles) c.Travail.Wait(); Q.Tick(.02f); } printf("arrivee : %zu morceaux\n", Q.Poses.size()); assert(NuagesArrivee().Sol == 1.f); Q.EndPlay(EEndPlayReason::Quit);
	}
	// La mer : toute une planete d'eau sous un vent regulier donne la mer formee de Pierson et Moskowitz ; un vent plus fort, plus de vagues ; une cote au vent, presque rien
	{
		const Carte& C = NuagesLeSol().C; const D3 n = Unite(D3{ .5, .5, -.6 }); auto Air = [](double v) { return [v](D3, double, float* w) { w[0] = float(v); w[1] = 0.f; }; };
		double Avant = 0.; for (double v : { 5., 10., 20. }) { Mer M; M.Avance(C, n, n, .02, Air(v)); printf("vent de %.0f m/s : vagues de %.2f m, %.1f s\n", v, M.Hauteur(), M.Periode(0)); assert(M.Hauteur() > 1.8 * Avant && M.Hauteur() < .27 * v * v / 9.81 && M.Periode(0) < 8.2 * v / 9.81); Avant = M.Hauteur(); }
		{ const D3 b = Unite(D3{ .7, .7, -30000. / R }); Mer M; double h[2]; for (const int i : { 0, 1 }) { M = Mer(); M.Avance(C, b, b, .02, [i](D3, double, float* w) { w[0] = 0.f; w[1] = i ? 15.f : -15.f; }); h[i] = M.Hauteur(); } printf("a 30 km d'une cote, 15 m/s : %.2f m si le vent vient de terre, %.2f m s'il vient du large\n", h[0], h[1]); assert(h[0] < .45 * h[1] && h[0] > .5); }
		// Le vent se leve : rien sous 1,9 m/s, puis des vagues qui s'allongent ; il tourne : l'ancienne mer devient une houle qui s'use ; les vagues courtes naissent les premieres et meurent les premieres
		{
			auto Depuis = [](double v, double h, double avant) { return [=](D3, double a, float* w) { w[0] = a < h ? float(v) : 0.f; w[1] = a < h ? 0.f : float(avant); }; }; double av = 0., la = 0.; { Mer M; M.Avance(C, n, n, .02, Air(1.8)); assert(M.Hauteur() == 0. && M.Mouton == 0.f); }
			for (const double h : { .5, 3., 12. }) { Mer M; M.Avance(C, n, n, .02, Depuis(10., h, 0.)); printf("10 m/s depuis %.1f h : %.2f m, %.1f s\n", h, M.Hauteur(), M.Periode(0)); assert(M.Hauteur() > 1.2 * av && M.Periode(0) > la); av = M.Hauteur(); la = M.Periode(0); } assert(av > 1.4 && av < 2.3);
			av = 99.; for (const double h : { 1., 12., 36. }) { Mer M; M.Avance(C, n, n, .02, Depuis(0., h, 14.)); printf("le vent est tombe depuis %.0f h : vagues %.2f m, houle %.2f m, %.1f s\n", h, M.Force(M.M0[0], 0.), M.Force(M.M0[1], 0.), M.Periode(1)); assert(M.M0[0] == 0. && M.Force(M.M0[1], 0.) < av && M.Force(M.M0[1], 0.) > 1.); av = M.Force(M.M0[1], 0.); }
			{ Mer M; M.Avance(C, n, n, .02, Depuis(12., 6., 14.)); int ho = 0; for (int i : M.Sorte) ho += i; printf("le vent a tourne depuis 6 h : vagues %.2f m, houle %.2f m, %d trains de houle\n", M.Force(M.M0[0], 0.), M.Force(M.M0[1], 0.), ho); assert(ho >= 3 && ho <= 9 && M.M0[0] > .05 && M.M0[1] > .05); double v = 0.; for (const auto& t : M.Train) v += t[2] * t[2]; assert(std::fabs(v / (M.M0[0] + M.M0[1]) - 1.) < .25); }
			Mer M; for (float& x : M.Courte) x = 1e-6f; M.Clapote(8., 600.); assert(M.Courte[11] > .002f && M.Courte[0] < 1e-4f); M.Clapote(8., 1e7); double v = 0.; for (float x : M.Courte) v += x; printf("pentes du clapot a 8 m/s : %.4f (Cox et Munk, quatre cinquiemes : %.4f)\n", v, .8 * (.003 + .00512 * 8.)); assert(std::fabs(v / (.8 * (.003 + .00512 * 8.)) - 1.) < .2); const float g = M.Courte[0], p = M.Courte[11]; M.Clapote(0., 300.); assert(M.Courte[11] / p < .5f && M.Courte[0] / g > .8f); M.Clapote(0., 0.); assert(M.Courte[0] > 0.f);
			const float Rafale[2] = { 0.f, 15.f }; M = Mer(); M.Avance(C, n, n, .02, Air(5.), Rafale); assert(M.Vent[1] == 15.f && M.Mouton > .001f && M.Mouton < .02f);
		}
		Mer& M = NuagesLaMer(); M = Mer(); M.Avance(C, n, n, .02, Air(12.)); const double Plein = M.Hauteur(); for (int i = 0; i < 1500; ++i) M.Avance(C, n, n, .02, Air(0.)); printf("le vent tombe : %.2f m, puis %.2f m apres 30 s\n", Plein, M.Hauteur()); assert(M.Hauteur() < .3 * Plein);
		{ FILE* f = fopen(DOSSIER "/courants.bin", "wb"); std::vector<float> v(37, 1.f); v[0] = 3.f; std::fill(v.begin() + 19, v.end(), -.5f); fwrite(v.data(), 4, v.size(), f); fclose(f); Courants E; float r[2]; assert(E.Charge(DOSSIER "/courants.bin")); for (const D3 q : { n, D3{ -1., 1e-9, 0. }, D3{ 0., 0., 1. }, D3{ 0., 0., -1. } }) { E.Lis(q, r); assert(std::fabs(r[0] - 1.f) < 1e-5 && std::fabs(r[1] + .5f) < 1e-5); } assert(!E.Charge(DOSSIER "/rien") && (E.Lis(n, r), r[0] == 0.f)); }
		// Un train garde sa phase quand l'origine du monde change, et la somme a l'ecart-type annonce
		M = Mer(); M.Avance(C, n, n, .02, Air(12.)); auto Haut = [&](D3 p, D3 a) { NuagesMer::float4 T[12]; memcpy(T, M.Train, sizeof(T)); const FVector x = Monde(FAxes(a), p * R) / 100.; return double(NuagesMer::Houle(T, float(x.X), float(x.Y), 1000.f, 0.f, 0.f, 0.f).x); };
		const D3 b = Unite(n + FAxes(n).Sud * (400. / R)); const double h0 = Haut(b, n); M.Avance(C, n, b, 0., Air(12.)); assert(std::fabs(Haut(b, b) - h0) < .05);
		NuagesMer::float4 T[12]; memcpy(T, M.Train, sizeof(T)); double s = 0., s2 = 0., pres = 0.; for (int i = 0; i < 40000; ++i) { const float x = 7.3f * float(i), y = 3.1f * float(i % 977); const double h = NuagesMer::Houle(T, x, y, 1000.f, 0.f, 0.f, 0.f).x; s += h; s2 += h * h; pres = std::max(pres, std::fabs(double(NuagesMer::Houle(T, x, y, 1.f, 0.f, 0.f, 0.f).x))); }
		s /= 40000.; s2 = std::sqrt(s2 / 40000. - s * s); printf("houle : moyenne %.3f m, ecart-type %.3f pour %.3f voulu ; par 1 m de fond, %.2f m au plus\n", s, s2, std::sqrt(M.M0[0] + M.M0[1]), pres); assert(std::fabs(s) < .05 && std::fabs(s2 / std::sqrt(M.M0[0] + M.M0[1]) - 1.) < .1 && pres < 1.);
		// La pente rendue est bien celle de la hauteur, le fond qui remonte compris
		for (const float d : { 1.3f, 9.f, 200.f }) for (int i = 0; i < 50; ++i) { const float x = 11.f * float(i), e = .02f; auto H = [&](float u) { return NuagesMer::Houle(T, x + u, 5.f, d + .03f * u, .03f, 0.f, 0.f); }; const double vu = (H(e).x - H(-e).x) / (2. * e); assert(std::fabs(vu - H(0.f).y) < .05 + .25 * std::fabs(vu)); }
		const auto K = Prepare({ 5, 6, 30, 30 }); assert(K->Te.Num() > 0 && K->Ue.Num() == K->Pe.Num() && K->Ve.Num() == K->Pe.Num() && K->Ue[0].X > 50. && K->Ue[0].Y == 0.);
		// Le nageur monte et descend avec l'eau, et le courant l'emporte ; a terre, rien ne bouge
		ANuagesVisiteur N; N.Ou = n * (R + .3); N.Cap = { 0., 0., 1. }; N.SePose(); NuagesAncre() = n; M.Courant[0] = 1.f; M.Vent[0] = M.Vent[1] = 0.f; const D3 O = N.Ou; double haut = 0., bas = 0.; for (int i = 0; i < 900; ++i) { for (int j = 0; j < 12; ++j) M.Train[j][3] += .01f; N.Marche(1 / 60., FVector(0., 0., 0.), 0., 0., false); haut = std::max(haut, N.Onde); bas = std::min(bas, N.Onde); }
		printf("a la nage : de %.2f a %.2f m, emporte de %.1f m en 15 s\n", bas, haut, Dot(N.Ou - O, FAxes(n).Est)); assert(haut > .2 && bas < -.2 && std::fabs(Dot(N.Ou - O, FAxes(n).Est) - 15.) < .5 && std::fabs(N.Pieds + 1.5) < .01); M = Mer();
	}
	// Les pierres : sur une face, le monde retrouve la meme, on ne traverse pas les grosses et on monte sur les petites
	{
		int n = 0, arret = 0, monte = 0; for (int i = 0; i < 400000 && (arret < 4 || monte < 4); ++i) { const int e = 21 + i % 4; Pierre r, r2; const Cle c{ 4, e, (1 << (e - 1)) + i * 7, (1 << (e - 1)) + i * 3 }; if (!Tombe(Sol, c, r)) continue; ++n; assert(Tombe(Sol, c, r2) && r.D == r2.D && r.D <= 2.f * JOINT[r.sol.roche]);
			const float dessus = Pied(Sol, r.n) - r.sol.h; assert(dessus > .8f * r.haut); ANuagesVisiteur M; const FAxes B(r.n); M.Ou = Unite(r.n - B.Est * (3. / R)) * (R + Sol.Altitude(r.n) + OEIL + .3); M.Cap = B.Est; M.bPied = true; M.SePose(); M.Pieds = Pied(Sol, Unite(M.Ou)); double pres = 9.; for (int k = 0; k < 300; ++k) { M.Marche(1 / 60., FVector(1., 0., 0.), 0., 0., false); pres = std::min(pres, Long(Unite(M.Ou) - r.n) * R); assert(!std::isnan(M.Ou.x)); }
			if (dessus > .8f && pres > .2) ++arret; else if (dessus < .3f && pres < .2) ++monte; }
		printf("pierres : %d essayees, %d arretent, %d s'enjambent\n", n, arret, monte); assert(arret > 3 && monte > 3);
	}
	assert(GlacePerdi(-600., 50.) > .9f && GlacePerdi(-1000., 300.) > .9f && GlacePerdi(0., 500.) == 0.f && GlacePerdi(-450., 300.) == 0.f);
	{      // Un vrai relief pose sur la planete : on retrouve ses points, son lac, et il se fond dans le pays autour ; les vues des photos y menent
		const int N = 3072, M = 1334; FILE* f = fopen(DOSSIER "/perdiguere.bin", "wb"); const int32 t[4] = { N, M, N / 4, 1 }; const float q[4] = { 42.7f, .5f, 2.f, 30.f }; fwrite("VRAI", 1, 4, f); fwrite(t, 4, 4, f); fwrite(q, 4, 4, f);
		auto H = [](double x, double y) { return float(2400. + .10 * x - .05 * y); }; std::vector<float> z(size_t(N) * N), w(size_t(M) * M); for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) z[size_t(j) * N + i] = H((i + .5 - N / 2) * 2., (N / 2 - j - .5) * 2.); for (int j = 0; j < M; ++j) for (int i = 0; i < M; ++i) w[size_t(j) * M + i] = H((i + .5 - M / 2) * 30., (M / 2 - j - .5) * 30.); fwrite(z.data(), 4, z.size(), f); fwrite(w.data(), 4, w.size(), f);
		std::vector<uint8_t> e(size_t(N) * N, 0), v(size_t(N / 4) * (N / 4), 0); for (int j = 1000; j < 1100; ++j) for (int i = 2000; i < 2100; ++i) e[size_t(j) * N + i] = 1; fwrite(e.data(), 1, e.size(), f); fwrite(v.data(), 1, v.size(), f); fwrite(v.data(), 1, v.size(), f); const float lac = 2600.f; fwrite(&lac, 4, 1, f); fclose(f);
		Terrain T; assert(T.Charge(DOSSIER "/sol.bin") && T.Perdi.N == N); const double la = std::asin(T.Perdi.n.z) * 180. / Pi; assert(la > 37. && la < 48.); double pire = 0.;
		for (const auto& [x, y] : { std::pair{ 0., 0. }, { 2000., -1500. }, { -2900., 2800. }, { 3050., 100. }, { 8000., -6000. } }) { Lieu l; float h, a, b; assert(T.Perdi.Lis(T.Perdi.Ou(x, y), .5f, l, h, a, b) == 1.f); pire = std::max(pire, double(std::fabs(h - H(x, y)))); assert(std::fabs(a - .10f) < .005f && std::fabs(b + .05f) < .005f && l.roche == GRANITE); const double vu = T.Altitude(T.Perdi.Ou(x, y), 2.f); assert(std::fabs(vu - H(x, y)) < (x < 7000. ? 3. : 20.)); }
		assert(pire < .6); { const Point p = T.Lis(T.Perdi.Ou(1030., 970.), 2.f); assert(p.eau == 2600.f && T.Lis(T.Perdi.Ou(0., 0.), 2.f).eau < 0.f); } { Lieu l; float h, a, b; assert(T.Perdi.Lis(T.Perdi.Ou(25000., 0.), 2.f, l, h, a, b) == 0.f && T.Perdi.Lis(T.Perdi.n * -1., 2.f, l, h, a, b) == 0.f); }
		double saut = 0.; for (int i = 0; i < 21000; i += 10) saut = std::max(saut, std::fabs(T.Altitude(T.Perdi.Ou(i + 10., 0.), 30.f) - T.Altitude(T.Perdi.Ou(i, 0.), 30.f))); printf("vrai relief : a %.2f m pres, plus grande marche sur 10 m jusqu'a la planete : %.1f m\n", pire, saut); assert(saut < 12.);
		NuagesOublieSol(); { const NuagesSol::Terrain& Le = NuagesLeSol(); ANuagesVisiteur P; NuagesAncre() = Le.Perdi.Ou(VUES[0].x, VUES[0].y); NuagesArrivee() = Arrivee{ true, 0.f, 0.f, 0 }; P.BeginPlay(); const FAxes B(Unite(P.Ou)); assert(P.bPied && P.Site == VUES[0].site && std::fabs(std::atan2(Dot(P.Cap, B.Est), -Dot(P.Cap, B.Sud)) * 180. / Pi - VUES[0].cap) < .01); P.Va(VUES[2]); assert(!P.bPied && std::fabs(Long(P.Ou) - R - OEIL - Pied(Le, Unite(P.Ou)) - VUES[2].haut) < .1); NuagesArrivee() = Arrivee(); } remove(DOSSIER "/perdiguere.bin");
	}
	UProceduralMeshComponent::nb = avant; J.Ou = Unite(J.Ou) * (R + 3e6); J.Vole(0., FVector(0., 0., 0.), 0., 0., 1.); Cam.ou = J.GetActorLocation(); for (int i = 0; i < 700; ++i) { S.Tick(1 / 60.f); for (auto& c : S.Chantiers) c.Travail.Wait(); for (auto& c : S.Tailles) c.Travail.Wait(); }
	printf("en memoire : %d au sol, %d apres etre remonte\n", avant, UProceduralMeshComponent::nb); assert(avant < 2500 && UProceduralMeshComponent::nb < 300);      // ce qui ne sert plus est rendu
	const double T0 = J.Site; J.Vole(1 / 60., FVector(), 90., 200., 1.); assert(J.Site == 89. && T0 < 89.); S.EndPlay(EEndPlayReason::Quit); remove(DOSSIER "/sol.bin"); puts("Tout est bon.");
}
