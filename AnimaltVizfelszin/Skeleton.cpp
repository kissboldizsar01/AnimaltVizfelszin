//=============================================================================================
// Mintaprogram: Zold háromszog. Ervenyes 2025.-tol
//
// A beadott program csak ebben a fajlban lehet, a fajl 1 byte-os ASCII karaktereket tartalmazhat, BOM kihuzando.
// Tilos:
// - mast "beincludolni", illetve mas konyvtarat hasznalni
// - faljmuveleteket vegezni a printf-et kiveve
// - mashonnan atvett programresszleteket forrasmegjeloles nelkul felhasznalni, ideértve ChatGPT-t és társait is
// - felesleges programsorokat a beadott programban hagyni 
// - felesleges kommenteket a beadott programba irni a forrasmegjelolest kommentjeit kiveve
// ---------------------------------------------------------------------------------------------
// A feladatot ANSI C++ nyelvu forditoprogrammal ellenorizzuk, a Visual Studio-hoz kepesti elteresekrol
// es a leggyakoribb hibakrol (pl. ideiglenes objektumot nem lehet referencia tipusnak ertekul adni)
// a hazibeado portal ad egy osszefoglalot.
// ---------------------------------------------------------------------------------------------
// A feladatmegoldasokban csak olyan OpenGL es GLM fuggvenyek hasznalhatok, amelyek az oran a feladatkiadasig elhangzottak 
//
// NYILATKOZAT
// ---------------------------------------------------------------------------------------------
// Nev    : Kiss Boldizsár
// Neptun : CPAWUC
// ---------------------------------------------------------------------------------------------
// ezennel kijelentem, hogy a feladatot magam keszitettem, es ha barmilyen segitseget igenybe vettem vagy
// mas szellemi termeket felhasznaltam, akkor a forrast es az atvett reszt kommentekben egyertelmuen jeloltem.
// A forrasmegjeloles kotelme vonatkozik az eloadas foliakat es a targy oktatoi, illetve a
// grafhazi doktor tanacsait kiveve barmilyen csatornan (szoban, irasban, Interneten, stb.) erkezo minden egyeb
// informaciora (keplet, program, algoritmus, stb.). Kijelentem, hogy a forrasmegjelolessel atvett reszeket is ertem,
// azok helyessegere matematikai bizonyitast tudok adni. Tisztaban vagyok azzal, hogy az atvett reszek nem szamitanak
// a sajat kontribucioba, igy a feladat elfogadasarol a tobbi resz mennyisege es minosege alapjan szuletik dontes.
// Tudomasul veszem, hogy a forrasmegjeloles kotelmenek megsertese eseten a hazifeladatra adhato pontokat
// negativ elojellel szamoljak el es ezzel parhuzamosan eljaras is indul velem szemben.
//=============================================================================================//=============================================================================================
#include "framework.h" // A keretrendszer deklarációi

const int winWidth = 1200, winHeight = 700;

struct Material {
	vec3 kd, ks, ka;
	float shininess;
};

vec3 lerp(vec3 a, vec3 b, float t) {
		return a * (1.0f - t) + b * t;
}

struct Light {
	vec3 La = vec3(0.15f, 0.20f, 0.25f);
	vec3 Le = vec3(1.0f, 1.0f, 1.0f);
	vec3 dir = vec3(1.0f, 2.0f, 1.0f);
};

const char* vertSource = R"(
#version 330 core

layout(location = 0) in vec2 vtxPos;

uniform mat4 MVP, M, Minv;
uniform vec4 waves[4], extraWaves[10];
uniform vec2 waveDirs[4];
uniform int nExtra;
uniform float t;

out vec3 wPos;
out vec3 wNormal;
out float wY;

void calculateWave(float x, float z, vec4 wave, vec2 waveDir, inout float y, inout float dydx, inout float dydz) {
	float A = wave.x;
	float k = wave.y;
	float omega = wave.z;
	float phi = wave.w;
	float dx = waveDir.x;
	float dz = waveDir.y;

	float phase = k * (dx * x + dz * z) + omega * t + phi;
	y += A * sin(phase);
	dydx += A * k * dx * cos(phase);
	dydz += A * k * dz * cos(phase);
}

void calculateExtraWave(float x, float z, vec4 extra, inout float y, inout float dydx, inout float dydz) {
	float cx = extra.x;
	float cz = extra.y;
	float t_click = extra.z;
	float age = t - t_click;

	vec2 delta = vec2(x - cx, z - cz);
	float r = length(delta);
	if(r < 0.001) return;

	float tDecay = 1.5 * exp(-age * 0.25);
	float sDecay = exp(-r * 0.08);
	float wp = 4.0 * r - 12.0 * age;

	float wavefront = 3.0 * age;
	float frontFade = smoothstep(wavefront + 2.0, wavefront - 2.0, r);

	y += tDecay * sDecay * sin(wp) * frontFade;

	float dydr = tDecay * sDecay * (-0.08 * sin(wp) + 4.0 * cos(wp)) * frontFade;

	dydx += dydr * delta.x / r;
	dydz += dydr * delta.y / r;
}

void main(){
	float x = vtxPos.x;
	float z = vtxPos.y;

	float y = 0.0;
	float dydx = 0.0;
	float dydz = 0.0;

	for(int i = 0; i < 4; i++){
		calculateWave(x, z, waves[i], waveDirs[i], y, dydx, dydz);
	}

	for(int i = 0; i < nExtra; i++){
		calculateExtraWave(x, z, extraWaves[i], y, dydx, dydz);
	}

	vec3 normal = normalize(vec3(-dydx, 1.0, -dydz));
	vec3 pos = vec3(x, y, z);
	wPos = (M * vec4(pos, 1.0)).xyz;
	wNormal = (vec4(normal, 0.0) * Minv).xyz;
	wY = y;

	gl_Position = MVP * vec4(pos, 1.0);
}

)";

const char* fragSource = R"(
#version 330 core

in vec3 wPos;
in vec3 wNormal;
in float wY;

uniform vec3 wEye;
uniform vec3 La, Le, lightDir;
uniform vec3 kd, ks, ka;
uniform float shininess, maxAmplitude;
uniform float dayFactor;

out vec4 outColor;

float computeFresnel(vec3 N, vec3 V) {
    return 0.02 + 0.98 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
}

vec3 computeBodyColor(vec3 N, vec3 L, vec3 H) {
    float depth = clamp((wY + maxAmplitude) / (2.0 * maxAmplitude), 0.0, 1.0);
    vec3 deepColor    = vec3(0.0, 0.1, 0.3);
    vec3 shallowColor = vec3(0.1, 0.6, 0.6);
    vec3 waterColor   = mix(deepColor, shallowColor, depth);

    float NdotL = max(dot(N, L), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    return ka * waterColor * La
         + kd * waterColor * NdotL * Le
         + ks * pow(NdotH, shininess) * Le;
}

vec3 computeSkyColor(vec3 reflDir) {
    float up = clamp(dot(reflDir, vec3(0, 1, 0)), 0.0, 1.0);
    vec3 dayZenith  = vec3(0.18, 0.42, 0.82);
    vec3 dayHorizon = vec3(0.65, 0.80, 0.95);
    vec3 nightColor = vec3(0.02, 0.02, 0.08);
    vec3 dayColor   = mix(dayHorizon, dayZenith, up);

    float sunsetT = smoothstep(0.1, 0.5, dayFactor) * (1.0 - smoothstep(0.5, 0.9, dayFactor));
    vec3 sunsetColor = vec3(0.95, 0.45, 0.1);
    dayColor = mix(dayColor, sunsetColor, sunsetT * (1.0 - up) * 0.7);

    vec3 skyColor = mix(nightColor, dayColor, dayFactor);

    float sunDot = dot(reflDir, normalize(lightDir));
    if(sunDot > 0.5){
        float sunGlow = smoothstep(0.97, 1.0, sunDot);
        vec3 sunColor = mix(vec3(3.0, 0.6, 0.1), vec3(2.5, 1.8, 1.0), smoothstep(0.1, 0.5, dayFactor));
        float visibility = smoothstep(-0.05, 0.15, lightDir.y);
        skyColor += sunColor * sunGlow * visibility;
    }

    float star = sin(reflDir.x * 70.0) * sin(reflDir.y * 100.0) * sin(reflDir.z * 85.0 + 1.7);
    star = smoothstep(0.75, 1.0, abs(star));
    skyColor += vec3(0.85, 0.9, 1.0) * star * (1.0 - dayFactor) * 1.8;

    return skyColor;
}

void main(){
    vec3 N = normalize(wNormal);
    vec3 V = normalize(wEye - wPos);
    vec3 L = normalize(lightDir);
    vec3 H = normalize(L + V);

    if (dot(N, V) < 0.0) N = -N;

    vec3 body = computeBodyColor(N, L, H);
    float fresnel = computeFresnel(N, V);
    vec3 reflDir = reflect(-V, N);
    vec3 skyColor = computeSkyColor(reflDir);

    vec3 radiance = mix(body, skyColor, fresnel);

    // Hab: alacsonyabb kuszob -> tobbet lat belole
    float foamAmount = smoothstep(0.6 * maxAmplitude, maxAmplitude, wY);
    radiance = mix(radiance, vec3(0.95, 0.97, 1.0), foamAmount);

    outColor = vec4(radiance, 1.0);
}
)";

const char* skyVertSource = R"(
#version 330 core
layout(location = 0) in vec2 pos;
out vec2 ndc;
void main(){
    ndc = pos;
    gl_Position = vec4(pos, 0.9999, 1.0);
}
)";

const char* skyFragSource = R"(
#version 330 core
in vec2 ndc;
out vec4 outColor;

uniform mat4 P, V;
uniform vec3 lightDir;
uniform float dayFactor;

void main(){
    // NDC -> vilagter irany visszaszamitas
    float tanHFov = tan(radians(45.0) / 2.0);
    float asp = 12.0 / 7.0;  // 1200/700
    
    vec3 forward = -vec3(V[0][2], V[1][2], V[2][2]);
    vec3 right   =  vec3(V[0][0], V[1][0], V[2][0]);
    vec3 up_vec  =  vec3(V[0][1], V[1][1], V[2][1]);
    
    vec3 worldDir = normalize(forward + right * (ndc.x * asp * tanHFov) + up_vec * (ndc.y * tanHFov));

    // Csak az eg latszik (y > 0)
    if(worldDir.y < 0.0) discard;

    float up = clamp(worldDir.y, 0.0, 1.0);

    // Nappal gradient
    vec3 dayZenith  = vec3(0.18, 0.42, 0.82);
    vec3 dayHorizon = vec3(0.65, 0.80, 0.95);
    vec3 dayColor   = mix(dayHorizon, dayZenith, pow(up, 0.6));

    // Napkelte/napnyugta glow a horizont közelében
    float sunsetT = smoothstep(0.1, 0.5, dayFactor) * (1.0 - smoothstep(0.5, 0.9, dayFactor));
    dayColor = mix(dayColor, vec3(0.95, 0.45, 0.1), sunsetT * (1.0 - up) * 0.7);

    // Ejjeli szin
    vec3 nightColor = vec3(0.01, 0.01, 0.06);

    vec3 col = mix(nightColor, dayColor, dayFactor);

    // Csillagok ejjel
    float star = sin(worldDir.x * 200.0) * sin(worldDir.y * 300.0) * sin(worldDir.z * 250.0 + 1.7);
    star = smoothstep(0.984, 1.0, abs(star)) * up;
    col += vec3(0.9, 0.95, 1.0) * star * (1.0 - dayFactor) * 2.0;

    // Napkorong
    vec3 L = normalize(lightDir);
    float sunDot = dot(worldDir, L);
    float visibility = smoothstep(-0.05, 0.15, L.y);
    if(sunDot > 0.9975){
        float sunGlow = smoothstep(0.9975, 1.0, sunDot);
        vec3 sunColor = mix(vec3(3.0, 0.6, 0.1), vec3(2.5, 1.8, 1.0), smoothstep(0.1, 0.5, dayFactor));
        col += sunColor * sunGlow * visibility;
    }

    outColor = vec4(col, 1.0);
}
)";

struct Camera {
	float fov = 45.0f * M_PI / 180.0f;
	float asp = 16.0f / 9.0f;
	float bp = 100.0f, fp = 0.1f;

	vec3 lookat = vec3(0, 0, 0);
	float phi = M_PI / 2.0f;
	float theta = 0.395f;
	float radius = 50.0f;
public:
	vec3 Eye() {
		return lookat + radius * vec3(
			cosf(theta) * cosf(phi),
			sinf(theta),
			cosf(theta) * sinf(phi)
		);
	}

	mat4 V() {
		return lookAt(Eye(), lookat, vec3(0, 1, 0));
	}

	mat4 P() {
		return perspective(fov, asp, fp, bp);
	}

	void Orbit(float dphi, float dtheta) {
		phi += dphi;
		float lo = -M_PI / 2.0f + 0.05f;
		float hi = M_PI / 2.0f - 0.05f;
		theta = fmaxf(lo, fminf(hi, theta + dtheta));
	}

	vec3 Forward() { return normalize(lookat - Eye()); }
	vec3 Right() { vec3 f = Forward(); return normalize(cross(f, vec3(0, 1, 0))); }

	vec3 RayDir(float cX, float cY) {
		float tanHFov = tanf(fov / 2.0f);
		vec3 f = Forward();
		vec3 r = Right();
		vec3 u = cross(r, f);
		return normalize(f + r * (cX * asp * tanHFov) + u * (cY * tanHFov));
	}

	void move(float forward, float right) {
		lookat += Forward() * forward + Right() * right;
	}
};

class SkyQuad {
	unsigned int vao, vbo;
public:
	void create() {
		float verts[] = { -1,-1, 1,-1, -1,1, 1,1 };
		glGenVertexArrays(1, &vao);
		glBindVertexArray(vao);
		glGenBuffers(1, &vbo);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
	}

	void draw(GPUProgram* skyProg) {
		glDepthMask(GL_FALSE);
		glBindVertexArray(vao);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		glDepthMask(GL_TRUE);
	}
};

class WaterSurface {
	unsigned int vao, vbo;
	int vertexCount;

	vec4 waves[4];
	vec2 waveDirs[4];
	float maxAmplitude;

	vec4 extraWaves[10];
	int nExtra;

	int gridWidth, gridHeight;

public:
	WaterSurface() {}

	std::vector<vec2> buildGridStrip(int N, float width, float height) {
		float halfWidth = width / 2.0f;
		float halfHeight = height / 2.0f;
		std::vector<vec2> vtx;
		for (int i = 0; i < N - 1; i++) {
			for (int j = 0; j < N; j++) {
				float x = -halfWidth + j * width / (N - 1);
				float z0 = -halfHeight + i * height / (N - 1);
				float z1 = -halfHeight + (i + 1) * height / (N - 1);
				vtx.push_back(vec2(x, z1));
				vtx.push_back(vec2(x, z0));
			}
			if (i < N - 2) {
				vtx.push_back(vtx.back());
				vtx.push_back(vec2(-halfWidth, -halfHeight + (i + 2) * height / (N - 1)));
			}
		}
		return vtx;
	}

	void create(int N = 200, float width = 20.0f, float height = 20.0f) {
		gridWidth = width;
		gridHeight = height;
		nExtra = 0;

		// Wave params: vec4(A, k=2*pi/lambda, omega, phi)
		waves[0] = vec4(0.30f, 2 * M_PI / 8.0f, 1.2f, 0.0f);
		waves[1] = vec4(0.15f, 2 * M_PI / 5.0f, 1.8f, 1.1f);
		waves[2] = vec4(0.10f, 2 * M_PI / 3.0f, 2.5f, 2.3f);
		waves[3] = vec4(0.05f, 2 * M_PI / 2.0f, 3.2f, 0.7f);

		waveDirs[0] = normalize(vec2(1.0f, 0.0f));
		waveDirs[1] = normalize(vec2(0.7f, 0.7f));
		waveDirs[2] = normalize(vec2(-0.5f, 0.8f));
		waveDirs[3] = normalize(vec2(0.3f, -0.9f));

		maxAmplitude = 0.0f;
		for (int i = 0; i < 4; i++) maxAmplitude += waves[i].x;

		std::vector<vec2> vtx = buildGridStrip(N, width, height);
		vertexCount = (int)vtx.size();

		glGenVertexArrays(1, &vao);
		glBindVertexArray(vao);
		glGenBuffers(1, &vbo);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(vec2), vtx.data(), GL_STATIC_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
	}

	void addExtraWave(float cx, float cz, float t) {
		if (nExtra < 10) {
			extraWaves[nExtra] = vec4(cx, cz, t, 0.0f);
			nExtra++;
		}
		else {
			for (int i = 0; i < 9; i++) {
				extraWaves[i] = extraWaves[i + 1];
			}
			extraWaves[9] = vec4(cx, cz, t, 0.0f);
		}
	}

	void PruneExtraWaves(float t) {
		const float MAX_AGE = 14.0f;
		int write = 0;
		for (int i = 0; i < nExtra; i++) {
			if (t - extraWaves[i].z < MAX_AGE) {
				extraWaves[write++] = extraWaves[i];
			}
		}
		nExtra = write;
	}

	void draw(GPUProgram *prog, Camera& camera, Light& light, float t, float dayFactor) {
		prog->Use();
		mat4 M = mat4(1.0f, 0.0f, 0.0f, 0.0f,
					  0.0f, 1.0f, 0.0f, 0.0f,
					  0.0f, 0.0f, 1.0f, 0.0f,
					  0.0f, 0.0f, 0.0f, 1.0f);
		mat4 Minv = mat4(1.0f, 0.0f, 0.0f, 0.0f,
						 0.0f, 1.0f, 0.0f, 0.0f,
						 0.0f, 0.0f, 1.0f, 0.0f,
						 0.0f, 0.0f, 0.0f, 1.0f);
		mat4 MVP = camera.P() * camera.V() * M;

		prog->setUniform(MVP, "MVP");
		prog->setUniform(M, "M");
		prog->setUniform(Minv, "Minv");
		prog->setUniform(t, "t");
		prog->setUniform(dayFactor, "dayFactor");

		for (int i = 0; i < 4; i++) {
			prog->setUniform(waves[i], "waves[" + std::to_string(i) + "]");
			prog->setUniform(waveDirs[i], "waveDirs[" + std::to_string(i) + "]");
		}

		// Extra hullamok
		prog->setUniform(nExtra, "nExtra");
		for (int i = 0; i < nExtra; i++) {
			prog->setUniform(extraWaves[i], "extraWaves[" + std::to_string(i) + "]");
		}

		// Fragment shader: megvilagitas
		prog->setUniform(camera.Eye(), "wEye");
		prog->setUniform(light.dir, "lightDir");
		prog->setUniform(light.La, "La");
		prog->setUniform(light.Le, "Le");

		// Fragment shader: anyagtulajdonsagok
		prog->setUniform(vec3(0.15f, 0.75f, 1.20f), "ka");
		prog->setUniform(vec3(0.05f, 0.25f, 0.40f), "kd");
		prog->setUniform(vec3(0.80f, 0.80f, 0.80f), "ks");
		prog->setUniform(300.0f, "shininess");
		prog->setUniform(maxAmplitude, "maxAmplitude");

		glBindVertexArray(vao);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, vertexCount);
	}
};


class MyApp : public glApp {
	GPUProgram* prog;
	WaterSurface* water;
	Camera camera;
	Light light;
	float timeOfDay = M_PI / 3.0f;
	float daySpeed = 0.04f;
	bool autoDay = false;
	float dayFactor = 1.0f;

	float currentTime = 0.0f;

	bool orbiting = false;
	int prevMouseX = 0, prevMouseY = 0;
	bool paused = false;

	GPUProgram* skyProg;
	SkyQuad* skyQuad;

public:
	MyApp() : glApp(3, 3, winWidth, winHeight, "AnimaltVizfelszin") {}

	void onInitialization() {
		camera.asp = (float)winWidth / winHeight;

		prog = new GPUProgram(vertSource, fragSource);
		water = new WaterSurface();
		water->create(200, 100.0f, 60.0f);

		glEnable(GL_DEPTH_TEST);     // z-buffer: helyes takaras
		glDisable(GL_CULL_FACE);     // ketoldalas rajzolas — alulnezetbol is jol nez ki
		glClearColor(0.45f, 0.68f, 0.9f, 1.0f);

		skyProg = new GPUProgram(skyVertSource, skyFragSource);
		skyQuad = new SkyQuad();
		skyQuad->create();
	}

	void onDisplay() {
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glViewport(0, 0, winWidth, winHeight);

		skyProg->Use();
		skyProg->setUniform(camera.V(), "V");
		skyProg->setUniform(light.dir, "lightDir");
		skyProg->setUniform(dayFactor, "dayFactor");
		skyQuad->draw(skyProg);

		water->draw(prog, camera, light, currentTime, dayFactor);
	}

	void onMousePressed(MouseButton button, int pX, int pY) {
		if (button == MOUSE_LEFT) {
			orbiting = true;
			prevMouseX = pX;
			prevMouseY = pY;
		}
		if (button == MOUSE_RIGHT) {
			vec2 waterPos = RaycastToWater(pX, pY);
			water->addExtraWave(waterPos.x, waterPos.y, currentTime);
			refreshScreen();
		}
	}

	void onMouseMotion(int pX, int pY) {
		if (!orbiting) return;
		float dphi = -(pX - prevMouseX) * 0.005f;
		float dtheta = -(pY - prevMouseY) * 0.004f;
		camera.Orbit(dphi, dtheta);
		prevMouseX = pX;
		prevMouseY = pY;
		refreshScreen();
	}

	void onMouseReleased(MouseButton button, int pX, int pY) {
		if (button == MOUSE_LEFT) orbiting = false;
	}

	void onKeyboard(int key) {
		float step = 0.3f;
		if (key == 'w') { camera.move(step, 0); refreshScreen(); }
		else if (key == 's') { camera.move(-step, 0); refreshScreen(); }
		else if (key == 'a') { camera.move(0, -step); refreshScreen(); }
		else if (key == 'd') { camera.move(0, step); refreshScreen(); }
		else if (key == ' ') { paused = !paused; }
		else if (key == 'r') { water->create(200); refreshScreen(); }
		else if (key == 'n') { autoDay = !autoDay; }
		else if (key == '[') { timeOfDay -= 0.3f; updateSky(); refreshScreen(); }
		else if (key == ']') { timeOfDay += 0.3f; updateSky(); refreshScreen(); }
	}

	void onTimeElapsed(float startTime, float endTime) {
		float dt = endTime - startTime;
		if(!paused) currentTime = endTime;
		if (autoDay && !paused) {
			timeOfDay += daySpeed * dt;
			if (timeOfDay > 2.0f * M_PI) {
				timeOfDay -= 2.0f * M_PI;
			}
		}
		updateSky();
		water->PruneExtraWaves(currentTime);
		refreshScreen();
	}

private:
	vec2 RaycastToWater(int pX, int pY) {
		float cX = 2.0f * pX / winWidth - 1.0f;
		float cY = 1.0f - 2.0f * pY / winHeight;

		vec3 dir = camera.RayDir(cX, cY);
		vec3 eye = camera.Eye();

		if (fabsf(dir.y) < 0.001f) return vec2(0.0f);
		float tHit = -eye.y / dir.y;
		if (tHit < 0.0f) return vec2(0.0f);

		vec3 hit = eye + tHit * dir;
		return vec2(hit.x, hit.z);
	}

	void updateLightColors() {
		vec3 dayLe = lerp(vec3(0.85f, 0.45f, 0.15f), vec3(1.0f, 0.98f, 0.9f), fminf(1.0f, fmaxf(0.0f, (dayFactor - 0.1f) / 0.4f)));
		vec3 nightLe = vec3(0.08f, 0.09f, 0.16f);
		vec3 dayLa = vec3(0.15f, 0.2f, 0.25f);
		vec3 nightLa = vec3(0.02f, 0.02f, 0.05f);
		light.Le = lerp(nightLe, dayLe, dayFactor);
		light.La = lerp(nightLa, dayLa, dayFactor);
	}

	void updateBackground() {
		vec3 bgDay = vec3(0.45f, 0.68f, 0.9f);
		vec3 bgNight = vec3(0.01f, 0.01f, 0.06f);
		vec3 bg = lerp(bgNight, bgDay, dayFactor);
		glClearColor(bg.x, bg.y, bg.z, 1.0);
	}

	void updateSky() {
		float sunElev = sinf(timeOfDay);
		float sunAzim = cosf(timeOfDay);
		light.dir = normalize(vec3(sunAzim, sunElev, 0.4f));
		dayFactor = fmaxf(0.0f, fminf(1.0f, sunElev * 3.0f + 0.15f));
		updateLightColors();
		updateBackground();
	}
}app;