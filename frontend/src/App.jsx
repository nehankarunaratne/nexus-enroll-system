import React, { useContext } from 'react';
import { BrowserRouter, Routes, Route, Navigate } from 'react-router-dom';
import { AuthContext } from './context/AuthContext';
import Login from './pages/Login';
import StudentPortal from './pages/student/StudentPortal';
import FacultyPortal from './pages/faculty/FacultyPortal';
import AdminPortal from './pages/admin/AdminPortal';
import { LogOut } from 'lucide-react';

const ProtectedRoute = ({ children, allowedRoles }) => {
    const { user, loading } = useContext(AuthContext);
    if (loading) return <div>Loading...</div>;
    if (!user) return <Navigate to="/" />;
    if (!allowedRoles.includes(user.role)) return <div>Unauthorized</div>;
    return children;
};

const Layout = ({ children }) => {
    const { user, logout } = useContext(AuthContext);
    return (
        <div className="min-h-screen flex flex-col">
            <header className="bg-blue-900 text-white p-4 flex justify-between items-center shadow-md">
                <h1 className="text-xl font-bold">NexusEnroll System</h1>
                {user && (
                    <div className="flex items-center gap-4">
                        <span>Role: <strong className="uppercase">{user.role}</strong></span>
                        <button onClick={logout} className="flex items-center gap-1 hover:text-gray-300">
                            <LogOut size={16} /> Logout
                        </button>
                    </div>
                )}
            </header>
            <main className="flex-1 p-6">
                {children}
            </main>
        </div>
    );
}

function App() {
    return (
        <BrowserRouter>
            <Layout>
                <Routes>
                    <Route path="/" element={<Login />} />
                    <Route path="/student" element={<ProtectedRoute allowedRoles={['Student', 'Admin']}><StudentPortal /></ProtectedRoute>} />
                    <Route path="/faculty" element={<ProtectedRoute allowedRoles={['Faculty', 'Admin']}><FacultyPortal /></ProtectedRoute>} />
                    <Route path="/admin" element={<ProtectedRoute allowedRoles={['Admin']}><AdminPortal /></ProtectedRoute>} />
                </Routes>
            </Layout>
        </BrowserRouter>
    );
}

export default App;
