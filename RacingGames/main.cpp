#include <glad/glad.h>

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/constants.hpp>

#include <learnopengl/camera.h>
#include <learnopengl/filesystem.h>
#include <learnopengl/model.h>
#include <learnopengl/shader_m.h>

#include <my/car.h>
#include <my/fixed_camera.h>

#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <map>
#include <algorithm>
#include <cfloat>
#include <io.h>
#include <utility>
#include <numeric>
#include <ctime>
#include <iomanip> 

#include <my/Timer.h>
#include <my/TextRenderer.h>

// #define STB_IMAGE_WRITE_IMPLEMENTATION
// #include <stb_image_write.h>

#pragma comment(lib, "glfw3.lib")
#pragma comment(lib, "assimp.lib")
#pragma comment(lib, "freetype.lib")

// ------------------------------------------
// 函数声明
// ------------------------------------------

GLFWwindow* windowInit();
bool init();
void depthMapFBOInit();
void skyboxInit();

void setDeltaTime();
void changeLightPosAsTime();
void updateFixedCamera();

// 使用“&”引用性能更好
void renderLight(Shader& shader);
void renderCarAndCamera(Model& carModel, Shader& shader);
void renderScooterAndCamera(Model& scooterModel, Shader& shader); // 新：电瓶车渲染接口
void renderCar(Model& model, glm::mat4 modelMatrix, Shader& shader);
void renderScooter(Model& model, glm::mat4 modelMatrix, Shader& shader); // 新：电瓶车具体渲染
void renderStopSign(Model& model, Shader& shader);
void renderRaceTrack(Model& model, Shader& shader);
void renderSkyBox(Shader& shader);
bool IsPositionOnRaceTrack(const Model& raceTrackModel, const glm::vec3& worldPos, float tol = 0.15f);
int OnTrack(const Model& raceTrackModel, const glm::vec3& worldPos);
// 圆锥函数声明
void BuildStartCones();
void renderStartCones(Shader& shader, const glm::mat4& view, const glm::mat4& proj);
void RenderStartConesDepth(Shader& shader); 


// 新：可编辑网格结构与功能声明
struct EditableMesh {
    std::vector<float> vertices;   // pos(3) normal(3) tex(2)
    std::vector<unsigned int> indices;
    unsigned int VAO = 0, VBO = 0, EBO = 0;
    glm::vec3 bmin = glm::vec3(FLT_MAX);
    glm::vec3 bmax = glm::vec3(-FLT_MAX);
};

EditableMesh BuildCube();
EditableMesh BuildSphere(int slices = 24, int stacks = 16);
EditableMesh BuildCylinderLike(int sides, float bottomRadius, float topRadius, float height);
bool LoadOBJSimple(const std::string& path, EditableMesh& outMesh);
bool SaveOBJSimple(const std::string& path, const EditableMesh& mesh);
void UploadEditableMesh(EditableMesh& mesh);
glm::mat4 GetEditableModelMatrix();
EditableMesh* GetActiveEditableMesh();
void RenderEditableWithViewProj(Shader& shader, const glm::mat4& view, const glm::mat4& proj);
void RenderEditableDepth(Shader& shader);
void ZoomToFitEditable();
void LoadAnimationFramesFromFolder(const std::string& folder);
void UpdateAnimationPlayback(float dt);

void InitWolfAnimation();
void RenderWolf(Shader& shader, float dt, bool isShadowPass);

// 新：渲染整个场景（不改变全局 camera），使用传入的 view/proj
void renderSceneWithViewProj(Shader& shader, Model& scooterModel, Model& carModel, Model& raceTrackModel, Model& stopSignModel, const glm::mat4& view, const glm::mat4& proj);

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void handleKeyInput(GLFWwindow* window);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void takeScreenshot(const char* path, int width, int height);

unsigned int loadCubemap(vector<std::string> faces);

// ------------------------------------------
// 全局变量
// ------------------------------------------

// 计时器
Timer gameTimer;
TextRenderer* textRenderer = nullptr;

// 窗口尺寸
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// 渲染阴影时的窗口分辨率（会影响阴影的锯齿边情况）
const unsigned int SHADOW_WIDTH = 1024 * 10;
const unsigned int SHADOW_HEIGHT = 1024 * 10;

// 是否为线框图模式
bool isPolygonMode = false;

// 世界坐标系Y轴单位向量
glm::vec3 WORLD_UP(0.0f, 1.0f, 0.0f);

// 汽车
Car car(glm::vec3(-28.0f, 0.05f, -19.0f));
//电瓶
Car eCar(glm::vec3(-23.0f, 0.05f, -19.0f)); // 使用 eCar 跟踪电瓶车状态

// 调整电瓶车参数以获得与汽车相同的平滑度（可在此修改）
struct _InitConfigs { _InitConfigs(){
    // 基础上做微调：电瓶车稍慢但更灵活
    eCar.MovementSpeed = car.MovementSpeed * 0.8f;   // 比汽车慢 20%
    eCar.TurningSpeed = car.TurningSpeed * 1.5f;     // 转向更灵活（快 50%）
    // 减少 DelayFrameNum 使电瓶车更灵敏（更少滞后）
    eCar.DelayFrameNum = std::max(1, car.DelayFrameNum / 2);
}} _initConfigs;

// 相机
glm::vec3 cameraPos(0.0f, 2.0f, 5.0f);
Camera camera(cameraPos);
FixedCamera fixedCamera(cameraPos);
bool isCameraFixed = false;

// 输入状态（使用回调维护，避免按键抖动/重复事件）
bool keyCarForward = false;
bool keyCarBackward = false;
bool keyCarLeft = false;
bool keyCarRight = false;

bool keyScooterForward = false; // Y
bool keyScooterBackward = false; // H
bool keyScooterLeft = false; // G
bool keyScooterRight = false; // J

// --- TAB键长按检测变量 ---
bool isTabPressed = false;          // TAB 是否被按下
float tabPressStartTime = 0.0f;     // 按下的起始时间
bool tabActionHandled = false;      // 标记本次按键是否已经触发过长按动作
const float LONG_PRESS_THRESHOLD = 1.0f; // 长按判定阈值 (1.0秒)

// 定义初始位置常量，方便重置使用
const glm::vec3 CAR_INIT_POS(-0.6f, 0.05f, 0.0f);
const glm::vec3 SCOOTER_INIT_POS(1.4f, 0.05f, 0.0f);
const float INIT_YAW = -90.0f; // 默认朝向 (假设是 -90度)

// 光照相关属性
glm::vec3 lightPos(-1.0f, 1.0f, -1.0f);
glm::vec3 lightDirection = glm::normalize(lightPos);
glm::mat4 lightSpaceMatrix;

// 深度Map的ID
unsigned int depthMap;
unsigned int depthMapFBO;

// 将鼠标设置在屏幕中心
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;

// timing 用来平衡不同电脑渲染水平所產生的速度變化
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// 天空盒
unsigned int cubemapTextures[3] = {0, 0, 0};
unsigned int skyboxVAO, skyboxVBO;

// 天空盒顶点数据
const float skyboxVertices[] = {
    // positions
    -1.0f, 1.0f, -1.0f,
    -1.0f, -1.0f, -1.0f,
    1.0f, -1.0f, -1.0f,
    1.0f, -1.0f, -1.0f,
    1.0f, 1.0f, -1.0f,
    -1.0f, 1.0f, -1.0f,

    -1.0f, -1.0f, 1.0f,
    -1.0f, -1.0f, -1.0f,
    -1.0f, 1.0f, -1.0f,
    -1.0f, 1.0f, -1.0f,
    -1.0f, 1.0f, 1.0f,
    -1.0f, -1.0f, 1.0f,

    1.0f, -1.0f, -1.0f,
    1.0f, -1.0f, 1.0f,
    1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, -1.0f,
    1.0f, -1.0f, -1.0f,

    -1.0f, -1.0f, 1.0f,
    -1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, 1.0f,
    1.0f, -1.0f, 1.0f,
    -1.0f, -1.0f, 1.0f,

    -1.0f, 1.0f, -1.0f,
    1.0f, 1.0f, -1.0f,
    1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, 1.0f,
    -1.0f, 1.0f, 1.0f,
    -1.0f, 1.0f, -1.0f,

    -1.0f, -1.0f, -1.0f,
    -1.0f, -1.0f, 1.0f,
    1.0f, -1.0f, -1.0f,
    1.0f, -1.0f, -1.0f,
    -1.0f, -1.0f, 1.0f,
    1.0f, -1.0f, 1.0f
};

// 三组天空盒贴图路径（按键 1 / 2 / 3 切换）
const vector<std::string> faces1{
    FileSystem::getPath("asset/textures/skybox1/right.tga"),
    FileSystem::getPath("asset/textures/skybox1/left.tga"),
    FileSystem::getPath("asset/textures/skybox1/top.tga"),
    FileSystem::getPath("asset/textures/skybox1/bottom.tga"),
    FileSystem::getPath("asset/textures/skybox1/front.tga"),
    FileSystem::getPath("asset/textures/skybox1/back.tga")
};
const vector<std::string> faces2{
    FileSystem::getPath("asset/textures/skybox2/right.jpg"),
    FileSystem::getPath("asset/textures/skybox2/left.jpg"),
    FileSystem::getPath("asset/textures/skybox2/top.jpg"),
    FileSystem::getPath("asset/textures/skybox2/bottom.jpg"),
    FileSystem::getPath("asset/textures/skybox2/front.jpg"),
    FileSystem::getPath("asset/textures/skybox2/back.jpg")
};
const vector<std::string> faces3{
    FileSystem::getPath("asset/textures/skybox3/right.png"),
    FileSystem::getPath("asset/textures/skybox3/left.png"),
    FileSystem::getPath("asset/textures/skybox3/top.png"),
    FileSystem::getPath("asset/textures/skybox3/bottom.png"),
    FileSystem::getPath("asset/textures/skybox3/front.png"),
    FileSystem::getPath("asset/textures/skybox3/back.png")
};

// 索引为 0/1/2 分别对应 faces1/faces2/faces3
vector<vector<std::string>> skyboxFaces = { faces1, faces2, faces3 };
int currentSkyboxIndex = 2;

// 分屏模式开关
bool splitScreenMode = true; // 默认分屏，按 * 切换为自由视角

// ---------- 放到全局变量区域（与其它全局变量同一位置） ----------
static std::string g_maskPath;
static int g_maskWidth = 0;
static int g_maskHeight = 0;
static int g_maskChannels = 0;
static std::vector<unsigned char> g_maskPixels;
static bool g_maskLoaded = false;

// mask overlay 控制（放在已有 g_mask* 变量旁）
static unsigned int g_maskGLTex = 0;
static bool g_showMaskOverlay = true;
static float g_maskOverlayAlpha = 0.6f;    // 可用 +/- 调整
static glm::vec2 g_maskUVOffset = glm::vec2(0.0f, 0.0f);
static glm::vec2 g_maskUVScale  = glm::vec2(1.0f, 1.0f);
static float g_maskRotationDeg  = 0.0f;    // 以度为单位

// ---------- 基础建模/动画/材质控制 ----------
bool editMode = false;
EditableMesh currentEditable;
std::vector<EditableMesh> animationFrames;
size_t animationFrameIndex = 0;
bool animationPlaying = false;
float animationFrameTime = 0.1f;
float animationTimer = 0.0f;

glm::vec3 editablePosition(0.0f, 0.5f, 0.0f);
glm::vec3 editableRotation(0.0f);
glm::vec3 editableScale(1.0f);

glm::vec3 materialColor(0.8f, 0.6f, 0.3f);
float materialShininess = 32.0f;
bool useManualColor = true;

glm::vec3 editableLightColor(1.0f, 0.95f, 0.9f);
float lightIntensity = 1.0f;

std::string defaultImportPath;
std::string defaultExportPath;
std::string defaultAnimationFolder;

// 新：圆锥相关变量
EditableMesh coneLeftMesh;
EditableMesh coneRightMesh;
bool conesInitialized = false;
const glm::vec3 CONE_LEFT_LOCAL_OFFSET  = glm::vec3(-0.8f, 0.0f, 0.0f); // 兰博基尼左侧偏移（局部）
const glm::vec3 CONE_RIGHT_LOCAL_OFFSET = glm::vec3( 0.8f, 0.0f, 0.0f); // 滑板车右侧偏移（局部）
const glm::vec3 CONE_COLOR = glm::vec3(1.0f, 0.45f, 0.0f); // 橙色

// ------------------------------------------
// 狼动画相关变量
// ------------------------------------------
std::vector<EditableMesh> wolfFrames;      // 存储所有帧
int wolfFrameIndex = 0;                    // 当前帧索引
float wolfTimer = 0.0f;                    // 计时器
float wolfFrameDuration = 0.03f;           // 每帧持续时间 (约30fps)
glm::vec3 wolfScale(2.0f);                 // 狼的缩放大小 (根据模型实际大小调整)
glm::vec3 wolfRotation(0.0f, -90.0f, 0.0f);// 初始旋转 (假设狼头朝+Z, 需转-90度朝向跑道)

// ------------------------------------------
// main函数
// ------------------------------------------

int main()
{
    // ------------------------------
    // 初始化
    // ------------------------------

    // 窗口初始化
    GLFWwindow* window = windowInit();
    // OpenGL初始化
    bool isInit = init();
    if (window == NULL || !isInit) {
        return -1;
    }
    // 深度Map的FBO配置
    depthMapFBOInit();
    // 天空盒的配置
    skyboxInit();

    defaultImportPath = FileSystem::getPath("asset/custom/import.obj");
    defaultExportPath = FileSystem::getPath("asset/custom/export.obj");
    defaultAnimationFolder = FileSystem::getPath("asset/animation");

    // ------------------------------
    // 构建和编译着色器
    // ------------------------------

    // 为所有物体添加光照和阴影的shader
    Shader shader("shader/light_and_shadow.vs", "shader/light_and_shadow.fs");
    // 从太阳平行光角度生成深度信息的shader
    Shader depthShader("shader/shadow_mapping_depth.vs", "shader/shadow_mapping_depth.fs");
    // 天空盒shader
    Shader skyboxShader("shader/skybox.vs", "shader/skybox.fs");

    // 新：用于渲染 mask overlay 的 shader（需要在 disk 上创建对应的两个 shader 文件）
    Shader maskShader("shader/mask_overlay.vs", "shader/mask_overlay.fs");
    maskShader.use();
    maskShader.setInt("maskTex", 10); // 我们将把 mask 绑定到 GL_TEXTURE10
    maskShader.setFloat("overlayAlpha", g_maskOverlayAlpha);
    maskShader.setVec2("uvOffset", g_maskUVOffset);
    maskShader.setVec2("uvScale", g_maskUVScale);
    maskShader.setFloat("uvRotationDeg", g_maskRotationDeg);

    // ------------------------------
    // 模型加载
    // ------------------------------
    // 电瓶车模型
	Model scooterModel(FileSystem::getPath("asset/models/obj/scooter/scooter.obj"));
    // 汽车模型
    Model carModel(FileSystem::getPath("asset/models/obj/Lamborghini/Lamborghini.obj"));
    // 赛道模型
    Model raceTrackModel(FileSystem::getPath("asset/models/obj/race-track/race-track.obj"));
    // STOP牌模型
    Model stopSignModel(FileSystem::getPath("asset/models/obj/StopSign/StopSign.obj"));

    // ---------- 放在模型加载（raceTrackModel）之后，用于预加载并测试 mask ----------
    // 预加载 track_mask 用于判定（优先）
    {
        std::string candidate = FileSystem::getPath("asset/models/obj/track_mask/track_mask.png");
        int w = 0, h = 0, n = 0;
        unsigned char* data = stbi_load(candidate.c_str(), &w, &h, &n, 0);
        if (data) {
            g_maskPath = candidate;
            g_maskWidth = w;
            g_maskHeight = h;
            g_maskChannels = n;
            g_maskPixels.assign(data, data + (w * h * n));
            stbi_image_free(data);
            g_maskLoaded = true;
            std::cout << "[MASK] loaded: " << g_maskPath << " (" << w << "x" << h << ", ch=" << n << ")\n";
        } else {
            std::cout << "[MASK] not found at: " << candidate << "\n";
        }
    }

    // 在检测到 g_maskLoaded == true 后立即创建 GL 纹理（插入到你已有 mask 加载之后）
    if (g_maskLoaded && g_maskGLTex == 0) {
        glGenTextures(1, &g_maskGLTex);
        glBindTexture(GL_TEXTURE_2D, g_maskGLTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // 防止单通道行对齐问题
        GLenum fmt = GL_RED;
        if (g_maskChannels == 4) fmt = GL_RGBA;
        else if (g_maskChannels == 3) fmt = GL_RGB;
        else if (g_maskChannels == 1) fmt = GL_RED;
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, g_maskWidth, g_maskHeight, 0, fmt, GL_UNSIGNED_BYTE, g_maskPixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
        std::cout << "[MASK] GL texture created id=" << g_maskGLTex << "\n";
    }

    // ---------------------------------
    // shader 纹理配置
    // ---------------------------------

    shader.use();
    shader.setInt("diffuseTexture", 0);
    shader.setInt("shadowMap", 15); // 这里的15是指"GL_TEXTURE15"，需要与后面的对应
    shader.setInt("useManualColor", useManualColor ? 1 : 0);
    shader.setVec3("manualColor", materialColor);
    shader.setFloat("manualShininess", materialShininess);
    shader.setVec3("lightColor", editableLightColor);
    shader.setFloat("lightIntensity", lightIntensity);

    skyboxShader.use();
    skyboxShader.setInt("skybox", 0);

    // 创建默认可编辑体素（立方体）
    currentEditable = BuildCube();
    UploadEditableMesh(currentEditable);
    std::cout << "[EDIT] default cube created" << std::endl;

    // ---------------------------------
    // 圆锥相关初始化
    // ---------------------------------
    BuildStartCones();

    //狼
    InitWolfAnimation();

    // ---------------------------------
    // 计时器配置
    // ---------------------------------
    textRenderer = new TextRenderer(SCR_WIDTH, SCR_HEIGHT, "asset/fronts/arial.ttf");
    gameTimer.Start(); // 游戏开始，计时开始

    // ---------------------------------
    // 循环渲染
    // ---------------------------------

    while (!glfwWindowShouldClose(window)) {
        // 计算一帧的时间长度以便于使帧绘制速度均匀
        setDeltaTime();

        UpdateAnimationPlayback(deltaTime);

        // 随着时间改变光源位置
        // changeLightPosAsTime();

        // 监听按键
        handleKeyInput(window);

        // 渲染背景
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // ---------------------------------
        // 渲染获得场景的深度信息
        // ---------------------------------

        // 定义光源视见体，即阴影生成范围的正交投影矩阵
        glm::mat4 lightProjection = glm::ortho(
            -200.0f, 200.0f,
            -200.0f, 200.0f,
            -200.0f, 200.0f);
        // TODO lightPos跟随相机位置进行移动，使相机周围的地方总会生成影子
        glm::mat4 lightView = glm::lookAt(lightPos, glm::vec3(0.0f), WORLD_UP);
        lightSpaceMatrix = lightProjection * lightView;

        // 从光源角度渲染整个场景
        depthShader.use();
        depthShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);

        // 改变视口大小以便于进行深度的渲染
        glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);

        glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
        // 使用深度shader渲染生成场景
        glClear(GL_DEPTH_BUFFER_BIT);
        renderScooterAndCamera(scooterModel, depthShader); // 深度贴图也用单独函数
        renderCarAndCamera(carModel, depthShader);
        renderRaceTrack(raceTrackModel, depthShader);
        renderStopSign(stopSignModel, depthShader);
        RenderEditableDepth(depthShader);
        RenderStartConesDepth(depthShader);
        RenderWolf(depthShader, deltaTime, true);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // 复原视口
        glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // ---------------------------------
        // 模型渲染
        // ---------------------------------

        shader.use();

        // 设置光照相关属性
        renderLight(shader);

        car.UpdateDelayYaw();
        car.UpdateDelayPosition();
        // 更新电瓶车延迟状态以便渲染平滑
        eCar.UpdateDelayYaw();
        eCar.UpdateDelayPosition();

        // 汽车中点位置
        glm::vec3 carMidPos = car.getMidValPosition();
        int carOnTrackFlag = OnTrack(raceTrackModel, carMidPos);

        // 计算电瓶车世界位置（与 renderScooterAndCamera 相同逻辑）
        const glm::vec3 scooterRightOffsetLocal(0.6f, 0.0f, 0.0f);
        float angle = glm::radians(-eCar.getMidValYaw());
        glm::mat4 rotateMatrix(
            cos(angle), 0.0, sin(angle), 0.0,
            0.0, 1.0, 0.0, 0.0,
            -sin(angle), 0.0, cos(angle), 0.0,
            0.0, 0.0, 0.0, 1.0);
        glm::vec3 worldRightOffset = glm::vec3(rotateMatrix * glm::vec4(scooterRightOffsetLocal, 1.0));
        glm::vec3 scooterWorldPos = eCar.getMidValPosition() + worldRightOffset;
        int scooterOnTrackFlag = OnTrack(raceTrackModel, scooterWorldPos);

        // 只在状态变化时更新窗口标题（放在计算 carOnTrack / scooterOnTrack 之后）
        static int prevCarOnTrack = -1;
        static int prevScooterOnTrack = -1;

        int curCar = carOnTrackFlag;
        int curScooter = scooterOnTrackFlag;

        if (curCar != prevCarOnTrack || curScooter != prevScooterOnTrack) {
            char titleBuf[128];
            snprintf(titleBuf, sizeof(titleBuf), "in race track: %d %d", curCar, curScooter);
            glfwSetWindowTitle(window, titleBuf);

            prevCarOnTrack = curCar;
            prevScooterOnTrack = curScooter;
        }

        // 切换为相机固定时，需要每次帧修改相机状态
        if (isCameraFixed) {
            updateFixedCamera();
        }

        // 使用shader渲染car 与 scooter（分别使用各自函数，允许独立调整）
        if (splitScreenMode) {
            // 左侧：汽车跟随视角
            glViewport(0, 0, SCR_WIDTH / 2, SCR_HEIGHT);
            // 清除该子视口的深度值，避免先前绘制影响另一半
            glClear(GL_DEPTH_BUFFER_BIT);
            shader.use();
            // 构造跟随汽车的摄像头位置
            float followDistCar = 5.0f;
            float followHeightCar = 2.0f;
            glm::vec3 carTarget = car.getMidValPosition();
            glm::vec3 camPosLeft = carTarget - car.Front * followDistCar + glm::vec3(0.0f, followHeightCar, 0.0f);
            glm::mat4 viewLeft = glm::lookAt(camPosLeft, carTarget, WORLD_UP);
            glm::mat4 projLeft = glm::perspective(glm::radians(camera.Zoom), (float)(SCR_WIDTH / 2) / (float)SCR_HEIGHT, 0.1f, 1000.0f);
            renderSceneWithViewProj(shader, scooterModel, carModel, raceTrackModel, stopSignModel, viewLeft, projLeft);

            // 渲染左侧天空盒
            glDepthFunc(GL_LEQUAL);
            skyboxShader.use();
            // remove translation from view
            glm::mat4 skyViewLeft = glm::mat4(glm::mat3(viewLeft));
            skyboxShader.setMat4("view", skyViewLeft);
            skyboxShader.setMat4("projection", projLeft);
            glBindVertexArray(skyboxVAO);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTextures[currentSkyboxIndex]);
            glDrawArrays(GL_TRIANGLES, 0, 36);
            // 恢复默认深度测试函数，避免影响右侧视口的绘制
            glDepthFunc(GL_LESS);

            // 右侧：电瓶车跟随视角
            glViewport(SCR_WIDTH / 2, 0, SCR_WIDTH / 2, SCR_HEIGHT);
            // 清除该子视口的深度值，避免左侧绘制残留影响右侧
            glClear(GL_DEPTH_BUFFER_BIT);
            shader.use();
            // 计算电瓶车世界位置（与 renderScooterAndCamera 相同逻辑）
            const glm::vec3 scooterRightOffsetLocal(0.6f, 0.0f, 0.0f);
            float angle = glm::radians(-eCar.getMidValYaw());
            glm::mat4 rotateMatrix(
                cos(angle), 0.0, sin(angle), 0.0,
                0.0, 1.0, 0.0, 0.0,
                -sin(angle), 0.0, cos(angle), 0.0,
                0.0, 0.0, 0.0, 1.0);
            glm::vec3 worldRightOffset = glm::vec3(rotateMatrix * glm::vec4(scooterRightOffsetLocal, 1.0));
            glm::vec3 scooterWorldPos = eCar.getMidValPosition() + worldRightOffset;

            float followDistScooter = 3.5f;
            float followHeightScooter = 1.6f;
            glm::vec3 camPosRight = scooterWorldPos - eCar.Front * followDistScooter + glm::vec3(0.0f, followHeightScooter, 0.0f);
            glm::mat4 viewRight = glm::lookAt(camPosRight, scooterWorldPos, WORLD_UP);
            glm::mat4 projRight = glm::perspective(glm::radians(camera.Zoom), (float)(SCR_WIDTH / 2) / (float)SCR_HEIGHT, 0.1f, 1000.0f);
            renderSceneWithViewProj(shader, scooterModel, carModel, raceTrackModel, stopSignModel, viewRight, projRight);

            // 渲染右侧天空盒
            glDepthFunc(GL_LEQUAL);
            skyboxShader.use();
            glm::mat4 skyViewRight = glm::mat4(glm::mat3(viewRight));
            skyboxShader.setMat4("view", skyViewRight);
            skyboxShader.setMat4("projection", projRight);
            glBindVertexArray(skyboxVAO);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTextures[currentSkyboxIndex]);
            glDrawArrays(GL_TRIANGLES, 0, 36);
            glDepthFunc(GL_LESS);

            // 复原视口到全屏用于后续UI（如果有）
            glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
        } else {
            // 单屏自由视角（现有逻辑）
            renderCarAndCamera(carModel, shader);
            renderScooterAndCamera(scooterModel, shader);
            {
                glm::mat4 view = camera.GetViewMatrix();
                glm::mat4 proj = camera.GetProjMatrix((float)SCR_WIDTH / (float)SCR_HEIGHT);
                renderStartCones(shader, view, proj);
                RenderEditableWithViewProj(shader, view, proj);
            }

            // --------------
            // 天空盒（单屏）
            glDepthFunc(GL_LEQUAL);
            skyboxShader.use();
            renderSkyBox(skyboxShader);
            glDepthFunc(GL_LESS);
        }

        // -------------------------------------------
        // 检测 TAB 长按
        // -------------------------------------------
        if (isTabPressed && !tabActionHandled) {
            // 计算按住了多久
            float pressDuration = glfwGetTime() - tabPressStartTime;
            if (pressDuration >= LONG_PRESS_THRESHOLD) {
                // 触发长按动作：清零并停止
                gameTimer.Reset();
                gameTimer.Stop(); // 清零后通常保持停止状态

                std::cout << "[TIMER] Reset (Long Press)" << std::endl;

                // 标记为已处理，这样松开 TAB 时就不会再次触发“短按切换”逻辑
                tabActionHandled = true;
            }
        }

        // ---------------------------------
        // 渲染 UI (计时器)
        // ---------------------------------
        gameTimer.Update(); // 更新时间逻辑

        // 开启混合以支持文字透明背景
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        // 关闭深度测试，确保 UI 永远在最上层
        glDisable(GL_DEPTH_TEST);

        std::string timeStr = "Time: " + gameTimer.GetTimeStr();
        // 在屏幕左上角绘制 (x=25, y=680)
        textRenderer->RenderText(timeStr, 25.0f, SCR_HEIGHT - 40.0f, 1.0f, glm::vec3(1.0f, 1.0f, 1.0f)); // 白色文字

        // 还可以显示当前是否在赛道上
        std::string statusStr = "Track Status: " + std::string(curCar ? "Safe" : "OFF-ROAD");
        glm::vec3 statusColor = curCar ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        textRenderer->RenderText(statusStr, 25.0f, SCR_HEIGHT - 80.0f, 0.8f, statusColor);

        // 恢复 OpenGL 状态
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        // ---------------------------------
        // 结束 UI 渲染
        // ---------------------------------

        // 交换缓冲区和调查IO事件（按下的按键,鼠标移动等）
        glfwSwapBuffers(window);

        // 轮询事件
        glfwPollEvents();
    }

    // 关闭glfw
    glfwTerminate();
    return 0;
}

// ------------------------------------------
// 其他函数
// ------------------------------------------


// ---------------------------------
// 初始化
// ---------------------------------

GLFWwindow* windowInit()
{
    // 初始化配置
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // 创建窗口
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, u8"RacingGamesDemo", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        system("pause");
        return NULL;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback); // 注册一次键盘回调来维护按键状态

    // 令GLFW捕捉用户的鼠标
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    return window;
}

bool init()
{
    // 加载所有OpenGL函数指针
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        system("pause");
        return false;
    }

    // 配置全局openGL状态
    glEnable(GL_DEPTH_TEST);

    return true;
}

// 深度图配置
void depthMapFBOInit()
{
    glGenFramebuffers(1, &depthMapFBO);
    // 创建深度纹理
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    // 把生成的深度纹理作为帧缓冲的深度缓冲
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// 天空盒配置
void skyboxInit()
{
    // skybox VAO
    glGenVertexArrays(1, &skyboxVAO);
    glGenBuffers(1, &skyboxVBO);
    glBindVertexArray(skyboxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), &skyboxVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    // 纹理加载：预加载所有三组天空盒纹理
    for (int i = 0; i < 3; ++i) {
        cubemapTextures[i] = loadCubemap(skyboxFaces[i]);
    }
}

// ---------------------------------
// 时间相关函数
// ---------------------------------

// 计算一帧的时间长度
void setDeltaTime()
{
    float currentFrame = glfwGetTime();
    deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;
}

void changeLightPosAsTime()
{
    float freq = 0.1;
    lightPos.x = 1.0 + cos(glfwGetTime() * freq) * -0.5f;
    lightPos.z = -1.0 + sin(glfwGetTime() * freq) * 0.5f;
    lightPos.y = 1.0 + cos(glfwGetTime() * freq) * 0.5f;
    lightDirection = glm::normalize(lightPos);
}

// ---------------------------------
// 相机位置更新
// ---------------------------------

void updateFixedCamera()
{
    // 自动逐渐复原Zoom为默认值
    camera.ZoomRecover();

    // 处理相机相对于车坐标系下的向量坐标转换为世界坐标系下的向量
    float angle = glm::radians(-car.getMidValYaw());
    glm::mat4 rotateMatrix(
        cos(angle), 0.0, sin(angle), 0.0,
        0.0, 1.0, 0.0, 0.0,
        -sin(angle), 0.0, cos(angle), 0.0,
        0.0, 0.0, 0.0, 1.0);
    glm::vec3 rotatedPosition = glm::vec3(rotateMatrix * glm::vec4(fixedCamera.getPosition(), 1.0));

    camera.FixView(rotatedPosition + car.getMidValPosition(), fixedCamera.getYaw() + car.getMidValYaw());
}

// ---------------------------------
// 渲染函数
// ---------------------------------

// 设置光照相关属性
void renderLight(Shader& shader)
{
    shader.setVec3("viewPos", camera.Position);
    shader.setVec3("lightDirection", lightDirection);
    shader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
    shader.setVec3("lightColor", editableLightColor);
    shader.setFloat("lightIntensity", lightIntensity);
    shader.setInt("useManualColor", 0);
    shader.setVec3("manualColor", materialColor);
    shader.setFloat("manualShininess", materialShininess);

    glActiveTexture(GL_TEXTURE15);
    glBindTexture(GL_TEXTURE_2D, depthMap);
}

void renderCarAndCamera(Model& carModel, Shader& shader)
{
    // 视图转换
    glm::mat4 viewMatrix = camera.GetViewMatrix();
    shader.setMat4("view", viewMatrix);
    // 投影转换
    glm::mat4 projMatrix = camera.GetProjMatrix((float)SCR_WIDTH / (float)SCR_HEIGHT);
    shader.setMat4("projection", projMatrix);

    // -------
    // 层级建模

    // 模型转换（使用 car 的位置/偏航）
    glm::mat4 modelMatrix = glm::mat4(1.0f);
    modelMatrix = glm::translate(modelMatrix, car.getMidValPosition());
    modelMatrix = glm::rotate(modelMatrix, glm::radians(car.getDelayYaw() / 2), WORLD_UP);

    // 同步 renderCar 的变换并直接绘制，避免外部符号依赖
    glm::mat4 finalMatrix = glm::rotate(modelMatrix, glm::radians(car.getYaw() - car.getDelayYaw() / 2), WORLD_UP);
    finalMatrix = glm::rotate(finalMatrix, glm::radians(-90.0f), WORLD_UP);
    finalMatrix = glm::scale(finalMatrix, glm::vec3(0.004f, 0.004f, 0.004f));

    shader.setMat4("model", finalMatrix);
    carModel.Draw(shader);
}

// 新：渲染电瓶车（带独立位置/缩放）
void renderScooterAndCamera(Model& scooterModel, Shader& shader)
{
    // 视图 & 投影（与汽车一致）
    glm::mat4 viewMatrix = camera.GetViewMatrix();
    shader.setMat4("view", viewMatrix);
    glm::mat4 projMatrix = camera.GetProjMatrix((float)SCR_WIDTH / (float)SCR_HEIGHT);
    shader.setMat4("projection", projMatrix);

    // 先计算电瓶车相对于世界的偏移，使其不与汽车重合
    // 在电瓶车本地坐标系中向右移动一点（x轴为右），然后把这个局部偏移旋转到世界坐标系
    const glm::vec3 scooterRightOffsetLocal(0.6f, 0.0f, 0.0f); // 向右移动 0.6 单位，可调整
    float angle = glm::radians(-eCar.getMidValYaw());
    glm::mat4 rotateMatrix(
        cos(angle), 0.0, sin(angle), 0.0,
        0.0, 1.0, 0.0, 0.0,
        -sin(angle), 0.0, cos(angle), 0.0,
        0.0, 0.0, 0.0, 1.0);
    glm::vec3 worldRightOffset = glm::vec3(rotateMatrix * glm::vec4(scooterRightOffsetLocal, 1.0));
    glm::vec3 scooterWorldPos = eCar.getMidValPosition() + worldRightOffset;

    // 层级建模（使用 scooterWorldPos 和 eCar 的偏航）
    glm::mat4 modelMatrix = glm::mat4(1.0f);
    modelMatrix = glm::translate(modelMatrix, scooterWorldPos);
    modelMatrix = glm::rotate(modelMatrix, glm::radians(eCar.getDelayYaw() / 2), WORLD_UP);

    // 渲染电瓶车（内部会应用单独的缩放与抬高）
    renderScooter(scooterModel, modelMatrix, shader);
}

// 新：渲染电瓶车，单独调整缩放和位置偏移
void renderScooter(Model& model, glm::mat4 modelMatrix, Shader& shader)
{
    // 额外的朝向偏移：向右旋转 90 度（顺时针看向上方为右）
    const float scooterYawOffsetDeg = -90.0f; // 右转 90 度，可改为 +90 根据模型方向调整
    // 局部抬高，避免埋入地面
    const glm::vec3 scooterLocalOffset(0.0f, 0.0f, 0.0f);
    // 缩放系数（可调整）
    const float scooterScale = 0.015f;
    const glm::vec3 scooterYawAxis = glm::vec3(0.0f, 0.0f, 1.0f); 

    // 在中点位置上先抬高
    modelMatrix = glm::translate(modelMatrix, scooterLocalOffset);
    // 应用电瓶车的偏航
    float baseYaw = eCar.getYaw() - eCar.getDelayYaw() / 2;
    // 先根据 baseYaw 绕 WORLD_UP 保持与车运动方向一致（如果不需要可移除）
    modelMatrix = glm::rotate(modelMatrix, glm::radians(baseYaw), WORLD_UP);
    // 再应用额外偏航绕自定义轴（用于把模型朝向调整为右转90度效果）
    modelMatrix = glm::rotate(modelMatrix, glm::radians(scooterYawOffsetDeg), scooterYawAxis);
    // 抵消模型原本自带的旋转（若模型导出方向不同仍需保留）
    modelMatrix = glm::rotate(modelMatrix, glm::radians(-90.0f), WORLD_UP);
    // 缩放（统一缩放）
    modelMatrix = glm::scale(modelMatrix, glm::vec3(scooterScale, scooterScale, scooterScale));

    shader.setMat4("model", modelMatrix);

    model.Draw(shader);
}

void renderStopSign(Model& model, Shader& shader)
{
    // 视图转换
    glm::mat4 viewMatrix = camera.GetViewMatrix();
    shader.setMat4("view", viewMatrix);
    // 模型转换
    glm::mat4 modelMatrix = glm::mat4(1.0f);
    modelMatrix = glm::translate(modelMatrix, glm::vec3(3.0f, 1.5f, -4.0f));
    modelMatrix = glm::rotate(modelMatrix, glm::radians(-120.0f), WORLD_UP);
    shader.setMat4("model", modelMatrix);
    // 投影转换
    glm::mat4 projMatrix = camera.GetProjMatrix((float)SCR_WIDTH / (float)SCR_HEIGHT);
    shader.setMat4("projection", projMatrix);

    model.Draw(shader);
}

void renderRaceTrack(Model& model, Shader& shader)
{
    // 视图转换
    glm::mat4 viewMatrix = camera.GetViewMatrix();
    shader.setMat4("view", viewMatrix);
    // 模型转换
    glm::mat4 modelMatrix = glm::mat4(1.0f);
    shader.setMat4("model", modelMatrix);
    // 投影转换
    glm::mat4 projMatrix = camera.GetProjMatrix((float)SCR_WIDTH / (float)SCR_HEIGHT);
    shader.setMat4("projection", projMatrix);

    model.Draw(shader);
}

void renderSkyBox(Shader& shader)
{
    // viewMatrix 通过构造，移除相机的移动
    glm::mat4 viewMatrix = glm::mat4(glm::mat3(camera.GetViewMatrix()));
    // 投影
    glm::mat4 projMatrix = camera.GetProjMatrix((float)SCR_WIDTH / (float)SCR_HEIGHT);

    shader.setMat4("view", viewMatrix);
    shader.setMat4("projection", projMatrix);

    glBindVertexArray(skyboxVAO);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTextures[currentSkyboxIndex]);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
}

// 初始化狼的动画数据
void InitWolfAnimation() {
    wolfFrames.clear();
    std::string baseDir = FileSystem::getPath("asset/models/wolf_run_obj/");
    std::string prefix = "Wolf_With_Baked_Action_Animations_For_Export";

    // 读取 0001 到 0017 帧
    for (int i = 1; i <= 17; ++i) {
        std::stringstream ss;
        // 格式化文件名：例如 ...Export0001.obj
        ss << baseDir << prefix << std::setw(4) << std::setfill('0') << i << ".obj";
        std::string path = ss.str();

        EditableMesh mesh;
        // 复用现有的 LoadOBJSimple
        if (LoadOBJSimple(path, mesh)) {
            UploadEditableMesh(mesh); // 生成 VAO/VBO
            wolfFrames.push_back(std::move(mesh));
        }
        else {
            std::cout << "[WOLF] Failed to load frame: " << path << std::endl;
        }
    }
    std::cout << "[WOLF] Loaded " << wolfFrames.size() << " frames." << std::endl;
}

// 渲染狼 (处理动画切换 + 位置变换)
void RenderWolf(Shader& shader, float dt, bool isShadowPass) {
    if (wolfFrames.empty()) return;

    // 1. 更新动画帧 (只在非阴影绘制时更新，避免一帧内多次跳变)
    if (!isShadowPass) {
        wolfTimer += dt;
        if (wolfTimer >= wolfFrameDuration) {
            wolfTimer = 0.0f;
            wolfFrameIndex = (wolfFrameIndex + 1) % wolfFrames.size();
        }
    }

    // 2. 设置模型矩阵 (放置在赛车初始位置)
    glm::mat4 model = glm::mat4(1.0f);

    // 位置：使用 CAR_INIT_POS，稍微抬高一点避免埋在地里
    glm::vec3 pos = CAR_INIT_POS + glm::vec3(2.0f, 0.05f, 2.0f);
    model = glm::translate(model, pos);

    // 旋转：调整朝向
    model = glm::rotate(model, glm::radians(wolfRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(wolfRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(wolfRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));

    // 缩放
    model = glm::scale(model, wolfScale);

    shader.setMat4("model", model);

    // 3. 设置材质颜色 (如果是主渲染阶段)
    if (!isShadowPass) {
        shader.setInt("useManualColor", 1);
        shader.setVec3("manualColor", glm::vec3(0.6f, 0.6f, 0.65f)); // 狼的颜色：灰白色
        shader.setFloat("manualShininess", 16.0f);
    }

    // 4. 绘制
    EditableMesh& currentMesh = wolfFrames[wolfFrameIndex];
    if (currentMesh.VAO != 0) {
        glBindVertexArray(currentMesh.VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(currentMesh.indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    // 恢复Shader状态
    if (!isShadowPass) {
        shader.setInt("useManualColor", 0);
    }
}

// 新：渲染整个场景（不改变全局 camera），使用传入的 view/proj
void renderSceneWithViewProj(Shader& shader, Model& scooterModel, Model& carModel, Model& raceTrackModel, Model& stopSignModel, const glm::mat4& view, const glm::mat4& proj)
{
    shader.setMat4("view", view);
    shader.setMat4("projection", proj);

    // 渲染汽车（使用 car 的位置/偏航）
    glm::mat4 carModelMatrix = glm::mat4(1.0f);
    carModelMatrix = glm::translate(carModelMatrix, car.getMidValPosition());
    carModelMatrix = glm::rotate(carModelMatrix, glm::radians(car.getDelayYaw() / 2), WORLD_UP);
    // 内联 renderCar 的变换逻辑以避免依赖其他实现
    glm::mat4 finalCar = glm::rotate(carModelMatrix, glm::radians(car.getYaw() - car.getDelayYaw() / 2), WORLD_UP);
    finalCar = glm::rotate(finalCar, glm::radians(-90.0f), WORLD_UP);
    finalCar = glm::scale(finalCar, glm::vec3(0.004f, 0.004f, 0.004f));
    shader.setMat4("model", finalCar);
    carModel.Draw(shader);

    // 渲染电瓶车（使用 eCar 的位置/偏航和右侧偏移）
    const glm::vec3 scooterRightOffsetLocal(0.6f, 0.0f, 0.0f);
    float angle = glm::radians(-eCar.getMidValYaw());
    glm::mat4 rotateMatrix(
        cos(angle), 0.0, sin(angle), 0.0,
        0.0, 1.0, 0.0, 0.0,
        -sin(angle), 0.0, cos(angle), 0.0,
        0.0, 0.0, 0.0, 1.0);
    glm::vec3 worldRightOffset = glm::vec3(rotateMatrix * glm::vec4(scooterRightOffsetLocal, 1.0));
    glm::vec3 scooterWorldPos = eCar.getMidValPosition() + worldRightOffset;

    glm::mat4 scooterModelMatrix = glm::mat4(1.0f);
    scooterModelMatrix = glm::translate(scooterModelMatrix, scooterWorldPos);
    scooterModelMatrix = glm::rotate(scooterModelMatrix, glm::radians(eCar.getDelayYaw() / 2), WORLD_UP);

    // renderScooter inline
    const float scooterYawOffsetDeg = -90.0f;
    const glm::vec3 scooterLocalOffset(0.0f, 0.0f, 0.0f);
    const float scooterScale = 0.015f;
    const glm::vec3 scooterYawAxis = glm::vec3(0.0f, 0.0f, 1.0f);

    scooterModelMatrix = glm::translate(scooterModelMatrix, scooterLocalOffset);
    float baseYaw = eCar.getYaw() - eCar.getDelayYaw() / 2;
    scooterModelMatrix = glm::rotate(scooterModelMatrix, glm::radians(baseYaw), WORLD_UP);
    scooterModelMatrix = glm::rotate(scooterModelMatrix, glm::radians(scooterYawOffsetDeg), scooterYawAxis);
    scooterModelMatrix = glm::rotate(scooterModelMatrix, glm::radians(-90.0f), WORLD_UP);
    scooterModelMatrix = glm::scale(scooterModelMatrix, glm::vec3(scooterScale, scooterScale, scooterScale));

    shader.setMat4("model", scooterModelMatrix);
    scooterModel.Draw(shader);

    // 渲染 StopSign
    glm::mat4 stopModelMatrix = glm::mat4(1.0f);
    stopModelMatrix = glm::translate(stopModelMatrix, glm::vec3(3.0f, 1.5f, -4.0f));
    stopModelMatrix = glm::rotate(stopModelMatrix, glm::radians(-120.0f), WORLD_UP);
    shader.setMat4("model", stopModelMatrix);
    stopSignModel.Draw(shader);

    // 渲染赛道
    glm::mat4 trackModelMatrix = glm::mat4(1.0f);
    shader.setMat4("model", trackModelMatrix);
    raceTrackModel.Draw(shader);

    RenderEditableWithViewProj(shader, view, proj);

    // render start cones (start positions are world-locked)
    renderStartCones(shader, view, proj);

    // 渲染狼
    RenderWolf(shader, deltaTime, false);

}

// ---------- 完整替换 IsPositionOnRaceTrack 的实现为仅使用 mask 的版本 ----------
bool IsPositionOnRaceTrack(const Model& raceTrackModel, const glm::vec3& worldPos, float tol)
{
    // 若没有加载到 mask，则直接返回 false（你已要求删除颜色判定）
    if (!g_maskLoaded) {
        // 可选：打印一次用于调试
        static bool warned = false;
        if (!warned) {
            std::cout << "[MASK] not loaded, IsPositionOnRaceTrack will always return false." << std::endl;
            warned = true;
        }
        return false;
    }

    // 遍历模型的每个 mesh / 三角形，找到包含 worldPos 的那个三角形，并用 UV 在 mask 上采样
    for (const auto& mesh : raceTrackModel.meshes) {
        const auto& verts = mesh.vertices;
        const auto& idx = mesh.indices;
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            const glm::vec3& v0 = verts[idx[i + 0]].Position;
            const glm::vec3& v1 = verts[idx[i + 1]].Position;
            const glm::vec3& v2 = verts[idx[i + 2]].Position;

            // 投影到 XZ 平面做包含测试
            glm::vec2 a(v0.x, v0.z);
            glm::vec2 b(v1.x, v1.z);
            glm::vec2 c(v2.x, v2.z);
            glm::vec2 p(worldPos.x, worldPos.z);

            glm::vec2 v0v1 = b - a;
            glm::vec2 v0v2 = c - a;
            glm::vec2 v0p  = p - a;
            float denom = v0v1.x * v0v2.y - v0v1.y * v0v2.x;
            if (fabs(denom) < 1e-6f) continue;
            float invDen = 1.0f / denom;
            float u = (v0p.x * v0v2.y - v0p.y * v0v2.x) * invDen;
            float v = (v0v1.x * v0p.y - v0v1.y * v0p.x) * invDen;
            float w = 1.0f - u - v;
            if (!(u >= -1e-4f && v >= -1e-4f && w >= -1e-4f)) continue;

            // 高度匹配检查
            float height = w * v0.y + u * v1.y + v * v2.y;
            if (fabs(worldPos.y - height) > tol) continue;

            // 必须有 UV 才能在 mask 上采样
            glm::vec2 uv0 = verts[idx[i + 0]].TexCoords;
            glm::vec2 uv1 = verts[idx[i + 1]].TexCoords;
            glm::vec2 uv2 = verts[idx[i + 2]].TexCoords;
            if (uv0 == glm::vec2(0.0f) && uv1 == glm::vec2(0.0f) && uv2 == glm::vec2(0.0f)) {
                // UV 无效，无法判断 -> 视为非赛道
                return false;
            }

            // 重心插值得到该点的 UV
            glm::vec2 uv = w * uv0 + u * uv1 + v * uv2;
            uv.x = glm::fract(uv.x); if (uv.x < 0.0f) uv.x += 1.0f;
            uv.y = glm::fract(uv.y); if (uv.y < 0.0f) uv.y += 1.0f;

            int px = static_cast<int>(uv.x * (g_maskWidth - 1));
            int py = static_cast<int>((1.0f - uv.y) * (g_maskHeight - 1)); // flip V
            px = std::max(0, std::min(px, g_maskWidth - 1));
            py = std::max(0, std::min(py, g_maskHeight - 1));

            // 3x3 邻域平均，优先使用 alpha 通道（若存在），否则使用 R 通道或单通道
            int sum = 0;
            int count = 0;
            for (int oy = -1; oy <= 1; ++oy) {
                int sy = py + oy;
                if (sy < 0 || sy >= g_maskHeight) continue;
                for (int ox = -1; ox <= 1; ++ox) {
                    int sx = px + ox;
                    if (sx < 0 || sx >= g_maskWidth) continue;
                    int idxpix = (sy * g_maskWidth + sx) * g_maskChannels;
                    if (idxpix < 0 || idxpix >= (int)g_maskPixels.size()) continue;
                    int value = 0;
                    if (g_maskChannels >= 4) value = g_maskPixels[idxpix + 3]; // alpha
                    else value = g_maskPixels[idxpix + 0]; // R or single channel
                    sum += value;
                    ++count;
                }
            }
            if (count == 0) return false;
            float avg = (float)sum / (float)count; // 0..255

            const float MASK_THR = 128.0f;
            bool isTrack = (avg >= MASK_THR); // >= 阈值表示赛道（因你说“赛道有图层，非赛道无图层/透明”）
            return isTrack;
        }
    }

    // 没有任何三角形命中 => 不在赛道上
    return false;
}

// 新增：OnTrack 实现（使用“#FFFFFF = 赛道外”判断）
int OnTrack(const Model& raceTrackModel, const glm::vec3& worldPos)
{
    // 找到第一个 diffuse 贴图的完整文件路径
    std::string texRelPath;
    for (const auto& mesh : raceTrackModel.meshes) {
        for (const auto& tex : mesh.textures) {
            if (tex.type == "texture_diffuse") {
                texRelPath = tex.path;
                break;
            }
        }
        if (!texRelPath.empty()) break;
    }
    if (texRelPath.empty()) {
        // 无法找到贴图，默认认为在赛道上（返回1）
        return 1;
    }

    std::string fullPath = raceTrackModel.directory + "/" + texRelPath;

    // 缓存贴图像素以避免每帧重复加载（简单缓存）
    static std::string s_cachedPath;
    static std::vector<unsigned char> s_pixels;
    static int s_w = 0, s_h = 0, s_c = 0;

    if (s_cachedPath != fullPath) {
        unsigned char* data = stbi_load(fullPath.c_str(), &s_w, &s_h, &s_c, 0);
        if (!data) {
            std::cout << "[OnTrack] failed to load texture: " << fullPath << std::endl;
            s_cachedPath.clear();
            return 1;
        }
        s_pixels.assign(data, data + (s_w * s_h * s_c));
        stbi_image_free(data);
        s_cachedPath = fullPath;
    }

    // 遍历 raceTrackModel 的三角形，找到包含 worldPos 的三角形并插值 UV（与 IsPositionOnRaceTrack 相同的投影/重心逻辑）
    for (const auto& mesh : raceTrackModel.meshes) {
        const auto& verts = mesh.vertices;
        const auto& idx = mesh.indices;
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            const glm::vec3& v0 = verts[idx[i + 0]].Position;
            const glm::vec3& v1 = verts[idx[i + 1]].Position;
            const glm::vec3& v2 = verts[idx[i + 2]].Position;

            // 在 XZ 平面做包含测试
            glm::vec2 a(v0.x, v0.z);
            glm::vec2 b(v1.x, v1.z);
            glm::vec2 c(v2.x, v2.z);
            glm::vec2 p(worldPos.x, worldPos.z);

            glm::vec2 v0v1 = b - a;
            glm::vec2 v0v2 = c - a;
            glm::vec2 v0p = p - a;
            float denom = v0v1.x * v0v2.y - v0v1.y * v0v2.x;
            if (fabs(denom) < 1e-6f) continue;
            float invDen = 1.0f / denom;
            float uu = (v0p.x * v0v2.y - v0p.y * v0v2.x) * invDen;
            float vv = (v0v1.x * v0p.y - v0v1.y * v0p.x) * invDen;
            float ww = 1.0f - uu - vv;
            if (!(uu >= -1e-4f && vv >= -1e-4f && ww >= -1e-4f)) continue;

            // 高度匹配（使用较宽容的 tol）
            float height = ww * v0.y + uu * v1.y + vv * v2.y;
            if (fabs(worldPos.y - height) > 0.15f) continue;

            // 需要 UV 才能采样
            glm::vec2 uv0 = verts[idx[i + 0]].TexCoords;
            glm::vec2 uv1 = verts[idx[i + 1]].TexCoords;
            glm::vec2 uv2 = verts[idx[i + 2]].TexCoords;
            if (uv0 == glm::vec2(0.0f) && uv1 == glm::vec2(0.0f) && uv2 == glm::vec2(0.0f)) {
                // 无有效 UV，无法判定 -> 认为在赛道上
                return 1;
            }

            // 重心插值 UV，处理重复/负值
            glm::vec2 uv = ww * uv0 + uu * uv1 + vv * uv2;
            uv.x = glm::fract(uv.x); if (uv.x < 0.0f) uv.x += 1.0f;
            uv.y = glm::fract(uv.y); if (uv.y < 0.0f) uv.y += 1.0f;

            int px = static_cast<int>(uv.x * (s_w - 1));
            int py = static_cast<int>((1.0f - uv.y) * (s_h - 1)); // flip V
            px = std::max(0, std::min(px, s_w - 1));
            py = std::max(0, std::min(py, s_h - 1));

            // 在 3x3 邻域内取平均颜色（若贴图有 alpha/多通道则取 RGB）
            int sumR = 0, sumG = 0, sumB = 0;
            int count = 0;
            for (int oy = -1; oy <= 1; ++oy) {
                int sy = py + oy;
                if (sy < 0 || sy >= s_h) continue;
                for (int ox = -1; ox <= 1; ++ox) {
                    int sx = px + ox;
                    if (sx < 0 || sx >= s_w) continue;
                    int idxpix = (sy * s_w + sx) * s_c;
                    if (idxpix < 0 || idxpix + (s_c - 1) >= (int)s_pixels.size()) continue;
                    int r = s_pixels[idxpix + 0];
                    int g = (s_c >= 3) ? s_pixels[idxpix + 1] : r;
                    int b = (s_c >= 3) ? s_pixels[idxpix + 2] : r;
                    sumR += r; sumG += g; sumB += b;
                    ++count;
                }
            }
            if (count == 0) return 1;
            int avgR = sumR / count;
            int avgG = sumG / count;
            int avgB = sumB / count;

            // 如果采样颜色为纯白 (#FFFFFF)，则定义为不在赛道上，返回 0；否则返回 1
            const int WHITE_THR = 250; // 容忍轻微压缩/压缩伪影
            bool isWhite = (avgR >= WHITE_THR && avgG >= WHITE_THR && avgB >= WHITE_THR);
            return isWhite ? 0 : 1;
        }
    }

    // 未命中任意三角形，默认不在赛道上 -> 返回 0（或可改为 1）
    return 0;
}

// ---------------------------------
// 可编辑网格&动画工具
// ---------------------------------

static void ComputeBounds(EditableMesh& mesh)
{
    mesh.bmin = glm::vec3(FLT_MAX);
    mesh.bmax = glm::vec3(-FLT_MAX);
    for (size_t i = 0; i + 7 < mesh.vertices.size(); i += 8) {
        glm::vec3 p(mesh.vertices[i + 0], mesh.vertices[i + 1], mesh.vertices[i + 2]);
        mesh.bmin = glm::min(mesh.bmin, p);
        mesh.bmax = glm::max(mesh.bmax, p);
    }
}

void UploadEditableMesh(EditableMesh& mesh)
{
    if (mesh.vertices.empty() || mesh.indices.empty()) return;
    ComputeBounds(mesh);

    if (mesh.VAO == 0) {
        glGenVertexArrays(1, &mesh.VAO);
        glGenBuffers(1, &mesh.VBO);
        glGenBuffers(1, &mesh.EBO);
    }
    glBindVertexArray(mesh.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.VBO);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(float), mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(unsigned int), mesh.indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

glm::mat4 GetEditableModelMatrix()
{
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, editablePosition);
    model = glm::rotate(model, glm::radians(editableRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(editableRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(editableRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, editableScale);
    return model;
}

EditableMesh* GetActiveEditableMesh()
{
    if (!animationFrames.empty()) {
        return &animationFrames[animationFrameIndex % animationFrames.size()];
    }
    if (!currentEditable.vertices.empty()) return &currentEditable;
    return nullptr;
}

void RenderEditableWithViewProj(Shader& shader, const glm::mat4& view, const glm::mat4& proj)
{
    EditableMesh* mesh = GetActiveEditableMesh();
    if (!mesh || mesh->VAO == 0 || mesh->indices.empty()) return;

    shader.setMat4("view", view);
    shader.setMat4("projection", proj);
    shader.setInt("useManualColor", useManualColor ? 1 : 0);
    shader.setVec3("manualColor", materialColor);
    shader.setFloat("manualShininess", materialShininess);

    glm::mat4 model = GetEditableModelMatrix();
    shader.setMat4("model", model);

    glBindVertexArray(mesh->VAO);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh->indices.size()), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    shader.setInt("useManualColor", 0);
}

void RenderEditableDepth(Shader& shader)
{
    EditableMesh* mesh = GetActiveEditableMesh();
    if (!mesh || mesh->VAO == 0 || mesh->indices.empty()) return;
    glm::mat4 model = GetEditableModelMatrix();
    shader.setMat4("model", model);
    glBindVertexArray(mesh->VAO);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh->indices.size()), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

EditableMesh BuildCube()
{
    EditableMesh mesh;
    const float v[] = {
        // positions          // normals           // tex
        -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,  0.0f, 0.0f,

        -0.5f, -0.5f,  0.5f,   0.0f,  0.0f, 1.0f,   0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,   0.0f,  0.0f, 1.0f,   1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,   0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,   0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,   0.0f,  0.0f, 1.0f,   0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,   0.0f,  0.0f, 1.0f,   0.0f, 0.0f,

        -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f, 0.0f,   1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  -1.0f,  0.0f, 0.0f,   1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f, 0.0f,   0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f, 0.0f,   0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  -1.0f,  0.0f, 0.0f,   0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f, 0.0f,   1.0f, 0.0f,

         0.5f,  0.5f,  0.5f,   1.0f,  0.0f, 0.0f,   1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,   1.0f,  0.0f, 0.0f,   1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,   1.0f,  0.0f, 0.0f,   0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,   1.0f,  0.0f, 0.0f,   0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,   1.0f,  0.0f, 0.0f,   0.0f, 0.0f,
         0.5f,  0.5f,  0.5f,   1.0f,  0.0f, 0.0f,   1.0f, 0.0f,

        -0.5f, -0.5f, -0.5f,   0.0f, -1.0f, 0.0f,   0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,   0.0f, -1.0f, 0.0f,   1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,   0.0f, -1.0f, 0.0f,   1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,   0.0f, -1.0f, 0.0f,   1.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,   0.0f, -1.0f, 0.0f,   0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,   0.0f, -1.0f, 0.0f,   0.0f, 1.0f,

        -0.5f,  0.5f, -0.5f,   0.0f,  1.0f, 0.0f,   0.0f, 1.0f,
         0.5f,  0.5f, -0.5f,   0.0f,  1.0f, 0.0f,   1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,   0.0f,  1.0f, 0.0f,   1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,   0.0f,  1.0f, 0.0f,   1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,   0.0f,  1.0f, 0.0f,   0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,   0.0f,  1.0f, 0.0f,   0.0f, 1.0f,
    };
    mesh.vertices.assign(v, v + sizeof(v) / sizeof(float));
    mesh.indices.resize(36);
    std::iota(mesh.indices.begin(), mesh.indices.end(), 0);
    ComputeBounds(mesh);
    return mesh;
}

EditableMesh BuildSphere(int slices, int stacks)
{
    EditableMesh mesh;
    slices = std::max(8, slices);
    stacks = std::max(6, stacks);
    for (int y = 0; y <= stacks; ++y) {
        float v = static_cast<float>(y) / stacks;
        float pitch = v * glm::pi<float>() - glm::half_pi<float>();
        for (int x = 0; x <= slices; ++x) {
            float u = static_cast<float>(x) / slices;
            float yaw = u * glm::two_pi<float>();
            glm::vec3 p(
                cos(pitch) * cos(yaw),
                sin(pitch),
                cos(pitch) * sin(yaw));
            glm::vec3 n = glm::normalize(p);
            mesh.vertices.push_back(p.x);
            mesh.vertices.push_back(p.y);
            mesh.vertices.push_back(p.z);
            mesh.vertices.push_back(n.x);
            mesh.vertices.push_back(n.y);
            mesh.vertices.push_back(n.z);
            mesh.vertices.push_back(u);
            mesh.vertices.push_back(1.0f - v);
        }
    }
    for (int y = 0; y < stacks; ++y) {
        for (int x = 0; x < slices; ++x) {
            int i0 = y * (slices + 1) + x;
            int i1 = i0 + 1;
            int i2 = i0 + (slices + 1);
            int i3 = i2 + 1;
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i1);
            mesh.indices.push_back(i1);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
        }
    }

    ComputeBounds(mesh);
    return mesh;
}

EditableMesh BuildCylinderLike(int sides, float bottomRadius, float topRadius, float height)
{
    EditableMesh mesh;
    sides = std::max(3, sides);
    float halfH = height * 0.5f;
    auto push = [&](const glm::vec3& p, const glm::vec3& n, const glm::vec2& uv) {
        mesh.vertices.insert(mesh.vertices.end(), { p.x, p.y, p.z, n.x, n.y, n.z, uv.x, uv.y });
    };

    // 侧面
    for (int i = 0; i <= sides; ++i) {
        float ang = glm::two_pi<float>() * static_cast<float>(i) / sides;
        float c = cos(ang), s = sin(ang);
        glm::vec3 pb(c * bottomRadius, -halfH, s * bottomRadius);
        glm::vec3 pt(c * topRadius, halfH, s * topRadius);
        glm::vec3 n = glm::normalize(glm::vec3(c, bottomRadius - topRadius, s));
        float u = static_cast<float>(i) / sides;
        push(pb, n, glm::vec2(u, 0.0f));
        push(pt, n, glm::vec2(u, 1.0f));
    }
    for (int i = 0; i < sides; ++i) {
        unsigned int b0 = i * 2;
        unsigned int t0 = b0 + 1;
        unsigned int b1 = (i + 1) * 2;
        unsigned int t1 = b1 + 1;
        mesh.indices.insert(mesh.indices.end(), { b0, t0, b1, t0, t1, b1 });
    }

    // 顶部盖子
    unsigned int topCenterIndex = static_cast<unsigned int>(mesh.vertices.size() / 8);
    push(glm::vec3(0.0f, halfH, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec2(0.5f, 0.5f));
    for (int i = 0; i <= sides; ++i) {
        float ang = glm::two_pi<float>() * static_cast<float>(i) / sides;
        float c = cos(ang), s = sin(ang);
        glm::vec3 p(c * topRadius, halfH, s * topRadius);
        glm::vec2 uv(c * 0.5f + 0.5f, s * 0.5f + 0.5f);
        push(p, glm::vec3(0.0f, 1.0f, 0.0f), uv);
    }
    for (int i = 0; i < sides; ++i) {
        mesh.indices.insert(mesh.indices.end(), { topCenterIndex, topCenterIndex + i + 1, topCenterIndex + i + 2 });
    }

    // 底部盖子
    unsigned int bottomCenterIndex = static_cast<unsigned int>(mesh.vertices.size() / 8);
    push(glm::vec3(0.0f, -halfH, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), glm::vec2(0.5f, 0.5f));
    for (int i = 0; i <= sides; ++i) {
        float ang = glm::two_pi<float>() * static_cast<float>(i) / sides;
        float c = cos(ang), s = sin(ang);
        glm::vec3 p(c * bottomRadius, -halfH, s * bottomRadius);
        glm::vec2 uv(c * 0.5f + 0.5f, s * 0.5f + 0.5f);
        push(p, glm::vec3(0.0f, -1.0f, 0.0f), uv);
    }
    for (int i = 0; i < sides; ++i) {
        mesh.indices.insert(mesh.indices.end(), { bottomCenterIndex, bottomCenterIndex + i + 2, bottomCenterIndex + i + 1 });
    }

    ComputeBounds(mesh);
    return mesh;
}

bool LoadOBJSimple(const std::string& path, EditableMesh& outMesh)
{
    std::ifstream in(path);
    if (!in.is_open()) {
        std::cout << "[OBJ] failed to open " << path << std::endl;
        return false;
    }
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> texcoords;
    std::vector<float> vertexData;
    std::vector<unsigned int> indices;
    std::map<std::string, unsigned int> vertCache;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string tag;
        iss >> tag;
        if (tag == "v") {
            float x, y, z; iss >> x >> y >> z; positions.emplace_back(x, y, z);
        } else if (tag == "vn") {
            float x, y, z; iss >> x >> y >> z; normals.emplace_back(x, y, z);
        } else if (tag == "vt") {
            float u, v; iss >> u >> v; texcoords.emplace_back(u, v);
        } else if (tag == "f") {
            std::vector<std::string> tokens;
            std::string tok;
            while (iss >> tok) tokens.push_back(tok);
            if (tokens.size() < 3) continue;
            auto getIndex = [&](const std::string& t) {
                auto it = vertCache.find(t);
                if (it != vertCache.end()) return it->second;
                int pi = 0, ti = 0, ni = 0;
                int slash1 = static_cast<int>(t.find('/'));
                int slash2 = static_cast<int>(t.find('/', slash1 + 1));
                if (slash1 == std::string::npos) {
                    pi = std::stoi(t);
                } else {
                    pi = std::stoi(t.substr(0, slash1));
                    if (slash2 != std::string::npos) {
                        if (slash2 > slash1 + 1)
                            ti = std::stoi(t.substr(slash1 + 1, slash2 - slash1 - 1));
                        if (slash2 + 1 < static_cast<int>(t.size()))
                            ni = std::stoi(t.substr(slash2 + 1));
                    } else {
                        ti = std::stoi(t.substr(slash1 + 1));
                    }
                }
                glm::vec3 p = (pi != 0 && static_cast<size_t>(abs(pi)) <= positions.size()) ? positions[(pi > 0 ? pi - 1 : positions.size() + pi)] : glm::vec3(0.0f);
                glm::vec3 n = (ni != 0 && static_cast<size_t>(abs(ni)) <= normals.size()) ? normals[(ni > 0 ? ni - 1 : normals.size() + ni)] : glm::vec3(0.0f);
                glm::vec2 uv = (ti != 0 && static_cast<size_t>(abs(ti)) <= texcoords.size()) ? texcoords[(ti > 0 ? ti - 1 : texcoords.size() + ti)] : glm::vec2(0.0f);
                unsigned int idx = static_cast<unsigned int>(vertexData.size() / 8);
                vertexData.insert(vertexData.end(), { p.x, p.y, p.z, n.x, n.y, n.z, uv.x, uv.y });
                vertCache[t] = idx;
                return idx;
            };
            for (size_t i = 1; i + 1 < tokens.size(); ++i) {
                unsigned int a = getIndex(tokens[0]);
                unsigned int b = getIndex(tokens[i]);
                unsigned int c = getIndex(tokens[i + 1]);
                indices.insert(indices.end(), { a, b, c });
            }
        }
    }

    bool hasNormal = false;
    for (size_t i = 0; i + 7 < vertexData.size(); i += 8) {
        if (vertexData[i + 3] != 0.0f || vertexData[i + 4] != 0.0f || vertexData[i + 5] != 0.0f) {
            hasNormal = true; break;
        }
    }
    if (!hasNormal && !indices.empty()) {
        std::vector<glm::vec3> acc(vertexData.size() / 8, glm::vec3(0.0f));
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            unsigned int ia = indices[i], ib = indices[i + 1], ic = indices[i + 2];
            glm::vec3 a(vertexData[ia * 8 + 0], vertexData[ia * 8 + 1], vertexData[ia * 8 + 2]);
            glm::vec3 b(vertexData[ib * 8 + 0], vertexData[ib * 8 + 1], vertexData[ib * 8 + 2]);
            glm::vec3 c(vertexData[ic * 8 + 0], vertexData[ic * 8 + 1], vertexData[ic * 8 + 2]);
            glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
            acc[ia] += n; acc[ib] += n; acc[ic] += n;
        }
        for (size_t i = 0; i < acc.size(); ++i) {
            glm::vec3 n = glm::normalize(acc[i]);
            vertexData[i * 8 + 3] = n.x;
            vertexData[i * 8 + 4] = n.y;
            vertexData[i * 8 + 5] = n.z;
        }
    }

    outMesh.vertices.swap(vertexData);
    outMesh.indices.swap(indices);
    ComputeBounds(outMesh);
    std::cout << "[OBJ] loaded " << path << " (" << outMesh.indices.size() / 3 << " tris)" << std::endl;
    return true;
}

bool SaveOBJSimple(const std::string& path, const EditableMesh& mesh)
{
    if (mesh.vertices.empty() || mesh.indices.empty()) {
        std::cout << "[OBJ] nothing to export" << std::endl;
        return false;
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        std::cout << "[OBJ] failed to open output " << path << std::endl;
        return false;
    }
    size_t vertCount = mesh.vertices.size() / 8;
    for (size_t i = 0; i < vertCount; ++i) {
        out << "v " << mesh.vertices[i * 8 + 0] << " " << mesh.vertices[i * 8 + 1] << " " << mesh.vertices[i * 8 + 2] << "\n";
    }
    for (size_t i = 0; i < vertCount; ++i) {
        out << "vt " << mesh.vertices[i * 8 + 6] << " " << mesh.vertices[i * 8 + 7] << "\n";
    }
    for (size_t i = 0; i < vertCount; ++i) {
        out << "vn " << mesh.vertices[i * 8 + 3] << " " << mesh.vertices[i * 8 + 4] << " " << mesh.vertices[i * 8 + 5] << "\n";
    }
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        unsigned int a = mesh.indices[i] + 1;
        unsigned int b = mesh.indices[i + 1] + 1;
        unsigned int c = mesh.indices[i + 2] + 1;
        out << "f " << a << "/" << a << "/" << a << " " << b << "/" << b << "/" << b << " " << c << "/" << c << "/" << c << "\n";
    }
    std::cout << "[OBJ] exported to " << path << std::endl;
    return true;
}

void LoadAnimationFramesFromFolder(const std::string& folder)
{
    animationFrames.clear();
    animationFrameIndex = 0;
    _finddata_t info;
    std::string pattern = folder + "\\*.obj";
    intptr_t handle = _findfirst(pattern.c_str(), &info);
    if (handle == -1L) {
        std::cout << "[ANIM] no frames in " << folder << std::endl;
        return;
    }
    std::vector<std::string> files;
    do {
        files.push_back(folder + "\\" + info.name);
    } while (_findnext(handle, &info) == 0);
    _findclose(handle);
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        EditableMesh frame;
        if (LoadOBJSimple(f, frame)) {
            UploadEditableMesh(frame);
            animationFrames.push_back(std::move(frame));
        }
    }
    animationPlaying = !animationFrames.empty();
    std::cout << "[ANIM] loaded " << animationFrames.size() << " frames" << std::endl;
}

void UpdateAnimationPlayback(float dt)
{
    if (!animationPlaying || animationFrames.empty()) return;
    animationTimer += dt;
    if (animationTimer >= animationFrameTime) {
        animationTimer = 0.0f;
        animationFrameIndex = (animationFrameIndex + 1) % animationFrames.size();
    }
}

void ZoomToFitEditable()
{
    EditableMesh* mesh = GetActiveEditableMesh();
    if (!mesh) return;
    glm::vec3 center = (mesh->bmin + mesh->bmax) * 0.5f;
    glm::vec3 extent = (mesh->bmax - mesh->bmin) * 0.5f;
    center = glm::vec3(GetEditableModelMatrix() * glm::vec4(center, 1.0f));
    extent *= glm::abs(editableScale);
    float radius = glm::length(extent) + 0.5f;
    if (radius < 0.5f) radius = 0.5f;
    glm::vec3 dir = glm::normalize(camera.Front);
    if (glm::length(dir) < 1e-4f) dir = glm::vec3(0.0f, 0.0f, -1.0f);
    camera.Position = center - dir * (radius * 3.0f) + glm::vec3(0.0f, radius * 0.5f, 0.0f);
}

// ---------------------------------
// 键盘/鼠标监听
// ---------------------------------

void handleKeyInput(GLFWwindow* window)
{
    // esc退出
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (!isCameraFixed) {
        // 相机 WSAD 前后左右 Space上 左Ctrl下
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            camera.ProcessKeyboard(FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            camera.ProcessKeyboard(BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            camera.ProcessKeyboard(LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            camera.ProcessKeyboard(RIGHT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
            camera.ProcessKeyboard(UP, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
            camera.ProcessKeyboard(DOWN, deltaTime);
    } else {
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            fixedCamera.ProcessKeyboard(CAMERA_LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            fixedCamera.ProcessKeyboard(CAMERA_RIGHT, deltaTime);
    }

    if (editMode) {
        float move = 5.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) editablePosition.z -= move;
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) editablePosition.z += move;
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) editablePosition.x -= move;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) editablePosition.x += move;
        if (glfwGetKey(window, GLFW_KEY_PAGE_UP) == GLFW_PRESS) editablePosition.y += move;
        if (glfwGetKey(window, GLFW_KEY_PAGE_DOWN) == GLFW_PRESS) editablePosition.y -= move;

        float rotateSpeed = 60.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) editableRotation.y -= rotateSpeed;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) editableRotation.y += rotateSpeed;

        float scaleStep = 1.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_MINUS) == GLFW_PRESS) {
            editableScale = glm::max(editableScale - glm::vec3(scaleStep), glm::vec3(0.05f));
        }
        if (glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS) {
            editableScale += glm::vec3(scaleStep);
        }

        float lightStep = 5.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS) lightPos.z -= lightStep;
        if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS) lightPos.z += lightStep;
        if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS) lightPos.x -= lightStep;
        if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) lightPos.x += lightStep;
        if (glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS) lightPos.y += lightStep;
        if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) lightPos.y -= lightStep;

        lightDirection = glm::normalize(lightPos);
    } else {
        // 车车移动 — 使用回调维护的布尔量以避免抖动/重复
        if (keyCarForward) {
            car.ProcessKeyboard(CAR_FORWARD, deltaTime);
            if (keyCarLeft) car.ProcessKeyboard(CAR_LEFT, deltaTime);
            if (keyCarRight) car.ProcessKeyboard(CAR_RIGHT, deltaTime);
            if (isCameraFixed) camera.ZoomOut();
        }
        if (keyCarBackward) {
            car.ProcessKeyboard(CAR_BACKWARD, deltaTime);
            if (keyCarLeft) car.ProcessKeyboard(CAR_LEFT, deltaTime);
            if (keyCarRight) car.ProcessKeyboard(CAR_RIGHT, deltaTime);
            if (isCameraFixed) camera.ZoomIn();
        }

        // 电瓶车移动（同理）
        if (keyScooterForward) {
            eCar.ProcessKeyboard(CAR_FORWARD, deltaTime);
            if (keyScooterLeft) eCar.ProcessKeyboard(CAR_LEFT, deltaTime);
            if (keyScooterRight) eCar.ProcessKeyboard(CAR_RIGHT, deltaTime);
        }
        if (keyScooterBackward) {
            eCar.ProcessKeyboard(CAR_BACKWARD, deltaTime);
            if (keyScooterLeft) eCar.ProcessKeyboard(CAR_LEFT, deltaTime);
            if (keyScooterRight) eCar.ProcessKeyboard(CAR_RIGHT, deltaTime);
        }
    }

    // 不再在此注册回调
}

// 修改 key_callback 来维护这些布尔值
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    // 摄像头等一次性按键行为仅在按下时触发
    if (key == GLFW_KEY_C && action == GLFW_PRESS) {
        isCameraFixed = !isCameraFixed;
        string info = isCameraFixed ? "切换为固定视角" : "切换为自由视角";
        std::cout << "[CAMERA]" << info << std::endl;
    }
    if (key == GLFW_KEY_X && action == GLFW_PRESS) {
        isPolygonMode = !isPolygonMode;
        if (isPolygonMode) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        else glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        string info = isPolygonMode ? "切换为线框图渲染模式" : "切换为正常渲染模式";
        std::cout << "[POLYGON_MODE]" << info << std::endl;
    }

    // 按 1/2/3 切换天空盒
    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_1) currentSkyboxIndex = 0;
        else if (key == GLFW_KEY_2) currentSkyboxIndex = 1;
        else if (key == GLFW_KEY_3) currentSkyboxIndex = 2;
    }

    // 车控制状态（通过 PRESS/RELEASE 设置布尔量）
    if (key == GLFW_KEY_UP) {
        keyCarForward = (action != GLFW_RELEASE);
    }
    if (key == GLFW_KEY_DOWN) {
        keyCarBackward = (action != GLFW_RELEASE);
    }
    if (key == GLFW_KEY_LEFT) {
        keyCarLeft = (action != GLFW_RELEASE);
    }
    if (key == GLFW_KEY_RIGHT) {
        keyCarRight = (action != GLFW_RELEASE);
    }

    // 电瓶车控制 Y/H/G/J
    if (key == GLFW_KEY_Y) keyScooterForward = (action != GLFW_RELEASE);
    if (key == GLFW_KEY_H) keyScooterBackward = (action != GLFW_RELEASE);
    if (key == GLFW_KEY_G) keyScooterLeft = (action != GLFW_RELEASE);
    if (key == GLFW_KEY_J) keyScooterRight = (action != GLFW_RELEASE);

    // 切换分屏模式：小键盘 '*' (GLFW_KEY_KP_MULTIPLY)
    if (key == GLFW_KEY_KP_MULTIPLY && action == GLFW_PRESS) {
        splitScreenMode = !splitScreenMode;
        std::cout << "[SCREEN] splitScreenMode = " << splitScreenMode << std::endl;
    }

    // -------------------------------------------
    // 车辆重置快捷键 (B, N, M)
    // -------------------------------------------
    if (action == GLFW_PRESS) {
        // B键：重置左侧车 (Car)
        if (!editMode && key == GLFW_KEY_B) {
            car.Reset(CAR_INIT_POS, 0.0f);
            std::cout << "[RESET] Car (Left) Reset!" << std::endl;
        }

        // N键：重置右侧车 (Scooter/eCar)
        if (!editMode && key == GLFW_KEY_N) {
            eCar.Reset(SCOOTER_INIT_POS, 0.0f);
            std::cout << "[RESET] Scooter (Right) Reset!" << std::endl;
        }

        // M键：重置两辆车 (Both)
        if (!editMode && key == GLFW_KEY_M) {
            car.Reset(CAR_INIT_POS, 0.0f);
            eCar.Reset(SCOOTER_INIT_POS, 0.0f);
            std::cout << "[RESET] Both Vehicles Reset!" << std::endl;
        }

        if (key == GLFW_KEY_SLASH) {
            editMode = !editMode;
            std::cout << "[EDIT] edit mode = " << editMode << std::endl;
        }
        if (key == GLFW_KEY_4) { currentEditable = BuildCube(); UploadEditableMesh(currentEditable); std::cout << "[EDIT] cube" << std::endl; }
        if (key == GLFW_KEY_5) { currentEditable = BuildSphere(); UploadEditableMesh(currentEditable); std::cout << "[EDIT] sphere" << std::endl; }
        if (key == GLFW_KEY_6) { currentEditable = BuildCylinderLike(24, 1.0f, 1.0f, 1.0f); UploadEditableMesh(currentEditable); std::cout << "[EDIT] cylinder" << std::endl; }
        if (key == GLFW_KEY_7) { currentEditable = BuildCylinderLike(24, 1.0f, 0.0f, 1.0f); UploadEditableMesh(currentEditable); std::cout << "[EDIT] cone" << std::endl; }
        if (key == GLFW_KEY_8) { currentEditable = BuildCylinderLike(6, 1.0f, 1.0f, 1.0f); UploadEditableMesh(currentEditable); std::cout << "[EDIT] prism" << std::endl; }
        if (key == GLFW_KEY_9) { currentEditable = BuildCylinderLike(6, 1.0f, 0.5f, 1.0f); UploadEditableMesh(currentEditable); std::cout << "[EDIT] frustum" << std::endl; }
        if (key == GLFW_KEY_F7) { if (LoadOBJSimple(defaultImportPath, currentEditable)) { UploadEditableMesh(currentEditable); ZoomToFitEditable(); } }
        if (key == GLFW_KEY_EQUAL) { SaveOBJSimple(defaultExportPath, currentEditable); }
        if (key == GLFW_KEY_COMMA) { LoadAnimationFramesFromFolder(defaultAnimationFolder); }
        if (key == GLFW_KEY_PERIOD) { animationPlaying = !animationPlaying; std::cout << "[ANIM] play=" << animationPlaying << std::endl; }
        if (key == GLFW_KEY_F11) { ZoomToFitEditable(); }

        if (editMode) {
            auto clamp01 = [](float v) { return std::max(0.0f, std::min(1.0f, v)); };
            float step = 0.05f;
            if (key == GLFW_KEY_R) materialColor.r = clamp01(materialColor.r + step);
            if (key == GLFW_KEY_F) materialColor.r = clamp01(materialColor.r - step);
            if (key == GLFW_KEY_G) materialColor.g = clamp01(materialColor.g + step);
            if (key == GLFW_KEY_V) materialColor.g = clamp01(materialColor.g - step);
            if (key == GLFW_KEY_B) materialColor.b = clamp01(materialColor.b + step);
            if (key == GLFW_KEY_N) materialColor.b = clamp01(materialColor.b - step);

            if (key == GLFW_KEY_SEMICOLON) materialShininess = std::min(256.0f, materialShininess + 4.0f);
            if (key == GLFW_KEY_APOSTROPHE) materialShininess = std::max(4.0f, materialShininess - 4.0f);

            if (key == GLFW_KEY_LEFT_BRACKET) lightIntensity = std::max(0.1f, lightIntensity - 0.1f);
            if (key == GLFW_KEY_RIGHT_BRACKET) lightIntensity = std::min(5.0f, lightIntensity + 0.1f);
        }
    }

    // -------------------------------------------
    // 计时器逻辑 (TAB)
    // -------------------------------------------
    if (key == GLFW_KEY_TAB) {
        if (action == GLFW_PRESS) {
            isTabPressed = true;
            tabPressStartTime = glfwGetTime();
            tabActionHandled = false; // 重置“已处理”标记
        }
        else if (action == GLFW_RELEASE) {
            isTabPressed = false;

            // 如果长按动作没有触发过，说明这是短按 -> 切换 开始/停止
            if (!tabActionHandled) {
                if (gameTimer.isRunning) {
                    gameTimer.Stop();
                    std::cout << "[TIMER] Paused" << std::endl;
                }
                else {
                    gameTimer.Start();
                    std::cout << "[TIMER] Started" << std::endl;
                }
            }
        }
    }

    if (key == GLFW_KEY_P && action == GLFW_PRESS) {
        // 生成时间戳文件名：screenshot_YYYYMMDD_HHMMSS.ppm
        std::time_t t = std::time(nullptr);
#if defined(_MSC_VER)
        std::tm tm;
        localtime_s(&tm, &t);
#else
        std::tm tm;
        localtime_r(&t, &tm);
#endif
        std::ostringstream oss;
        oss << "screenshot_" << std::put_time(&tm, "%Y%m%d_%H%M%S") << ".ppm";
        std::string fname = oss.str();

        takeScreenshot(fname.c_str(), SCR_WIDTH, SCR_HEIGHT);
    }
}

// 鼠标移动
void mouse_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (!isCameraFixed) {
        if (firstMouse) {
            lastX = xpos;
            lastY = ypos;
            firstMouse = false;
        }

        float xoffset = xpos - lastX;
        float yoffset = lastY - ypos; // 坐标翻转以对应坐标系

        lastX = xpos;
        lastY = ypos;

        camera.ProcessMouseMovement(xoffset, yoffset);
    }
}

// 鼠标滚轮
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camera.ProcessMouseScroll(yoffset);
}

// 改变窗口大小的回调函数
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    // 确保窗口匹配的新窗口尺寸
    glViewport(0, 0, width, height);
}

// 将六份纹理加载为一个cubemap纹理
unsigned int loadCubemap(vector<std::string> faces)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width, height, nrChannels;
    for (unsigned int i = 0; i < faces.size(); i++) {
        // 在 for 循环里，调试用打印
        std::cout << "Loading cubemap face: " << faces[i] << std::endl;
        unsigned char* data = stbi_load(faces[i].c_str(), &width, &height, &nrChannels, 0);
        if (!data) {
            std::cout << "  -> failed: " << stbi_failure_reason() << std::endl;
        } else {
            GLenum format = GL_RGB;
            if (nrChannels == 1) format = GL_RED;
            else if (nrChannels == 3) format = GL_RGB;
            else if (nrChannels == 4) format = GL_RGBA;

            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
            stbi_image_free(data);
        }
    }
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    return textureID;
}

// 图片保存为PPM格式
void takeScreenshot(const char* path, int width, int height)
{
    std::vector<GLubyte> pixels(3 * width * height);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) {
        std::cout << "Failed to save screenshot to " << path << std::endl;
        return;
    }
    out << "P6\n" << width << " " << height << "\n255\n";
    for (int y = height - 1; y >= 0; --y) {
        out.write(reinterpret_cast<char*>(pixels.data() + y * width * 3), width * 3);
    }
    std::cout << "Screenshot saved to " << path << std::endl;
}

// ------------------------------------------
// 其他函数实现
// ------------------------------------------

void BuildStartCones()
{
    // 使用 BuildCylinderLike 生成圆锥（bottomRadius, topRadius=0 => 圆锥）
    coneLeftMesh = BuildCylinderLike(24, 0.25f, 0.0f, 0.5f);  // 直径约 0.5，高 0.5
    coneRightMesh = coneLeftMesh;
    UploadEditableMesh(coneLeftMesh);
    UploadEditableMesh(coneRightMesh);
    conesInitialized = true;
    std::cout << "[CONE] start cones created" << std::endl;
}

void renderStartCones(Shader& shader, const glm::mat4& view, const glm::mat4& proj)
{
    if (!conesInitialized) return;

    // 设定视图/投影（调用者通常已经设置，但我们在此确保）
    shader.setMat4("view", view);
    shader.setMat4("projection", proj);

    // 使用手动颜色绘制（橙色）
    shader.setInt("useManualColor", 1);
    shader.setVec3("manualColor", CONE_COLOR);
    shader.setFloat("manualShininess", 32.0f);

    // 把圆锥底面抬到地面 y=0.05（BuildCylinderLike 生成的体心在 y=0，height=0.5 -> bottom = -0.25）
    // 因此需要往上移动 0.25 + 0.05 = 0.30
    const float groundY = 0.05f;
    const float raise = 0.25f + groundY;

    // 左侧圆锥（相对于车起点）
    {
        glm::mat4 model = glm::mat4(1.0f);
        glm::vec3 worldPos = CAR_INIT_POS + CONE_LEFT_LOCAL_OFFSET; // 起点 + 局部偏移（简单处理）
        worldPos.y = 0.0f; // 确保 y 基线
        model = glm::translate(model, worldPos + glm::vec3(0.0f, raise, 0.0f));
        // 微调尺寸（如果需要可增/减）
        model = glm::scale(model, glm::vec3(1.0f, 1.0f, 1.0f));
        shader.setMat4("model", model);
        glBindVertexArray(coneLeftMesh.VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(coneLeftMesh.indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    // 右侧圆锥（相对于滑板车起点）
    {
        glm::mat4 model = glm::mat4(1.0f);
        glm::vec3 worldPos = SCOOTER_INIT_POS + CONE_RIGHT_LOCAL_OFFSET;
        worldPos.y = 0.0f;
        model = glm::translate(model, worldPos + glm::vec3(0.0f, raise, 0.0f));
        model = glm::scale(model, glm::vec3(1.0f, 1.0f, 1.0f));
        shader.setMat4("model", model);
        glBindVertexArray(coneRightMesh.VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(coneRightMesh.indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    shader.setInt("useManualColor", 0);
}

void RenderStartConesDepth(Shader& shader)
{
    if (!conesInitialized) return;

    // depth shader 只需要 model 矩阵
    const float groundY = 0.05f;
    const float raise = 0.25f + groundY;

    // 左
    {
        glm::mat4 model = glm::mat4(1.0f);
        glm::vec3 worldPos = CAR_INIT_POS + CONE_LEFT_LOCAL_OFFSET;
        worldPos.y = 0.0f;
        model = glm::translate(model, worldPos + glm::vec3(0.0f, raise, 0.0f));
        shader.setMat4("model", model);
        glBindVertexArray(coneLeftMesh.VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(coneLeftMesh.indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    // 右
    {
        glm::mat4 model = glm::mat4(1.0f);
        glm::vec3 worldPos = SCOOTER_INIT_POS + CONE_RIGHT_LOCAL_OFFSET;
        worldPos.y = 0.0f;
        model = glm::translate(model, worldPos + glm::vec3(0.0f, raise, 0.0f));
        shader.setMat4("model", model);
        glBindVertexArray(coneRightMesh.VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(coneRightMesh.indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
}